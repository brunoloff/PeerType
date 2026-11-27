//! Packages (`@preview/...`): read from a cache folder on disk, and downloaded into it from
//! Typst Universe when allowed.

use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::Mutex;

use typst::diag::{FileError, FileResult, PackageError, PackageResult};
use typst::foundations::Bytes;
use typst::syntax::package::PackageSpec;
use typst::syntax::{FileId, Source, VirtualRoot};
use typst_kit::downloader::SystemDownloader;
use typst_kit::files::FsRoot;
use typst_kit::packages::{FsPackages, SystemPackages, UniversePackages};

/// Where packages come from.
enum Store {
    /// Only what is already in the cache.
    Cache(FsPackages),
    /// The cache, completed with downloads.
    Universe(SystemPackages),
}

/// The packages' files. Package versions never change, so what was read is kept; failures are
/// not, so that a package the app adds to the cache later is found.
pub struct Packages {
    store: Store,
    sources: Mutex<HashMap<FileId, Source>>,
    files: Mutex<HashMap<FileId, Bytes>>,
}

impl Packages {
    pub fn new(cache_dir: PathBuf, allow_downloads: bool) -> Self {
        let cache = FsPackages::new(cache_dir);
        let store = if allow_downloads {
            let agent = concat!("peertype-typst/", env!("CARGO_PKG_VERSION"));
            let universe = UniversePackages::new(SystemDownloader::new(agent));
            Store::Universe(SystemPackages::from_parts(None, Some(cache), universe))
        } else {
            Store::Cache(cache)
        };
        Self {
            store,
            sources: Mutex::default(),
            files: Mutex::default(),
        }
    }

    pub fn source(&self, id: FileId) -> FileResult<Source> {
        if let Some(source) = lock(&self.sources).get(&id) {
            return Ok(source.clone());
        }
        let bytes = self.file(id)?;
        let text = std::str::from_utf8(&bytes).map_err(|_| FileError::InvalidUtf8)?;
        let source = Source::new(id, text.to_string());
        lock(&self.sources).insert(id, source.clone());
        Ok(source)
    }

    pub fn file(&self, id: FileId) -> FileResult<Bytes> {
        if let Some(bytes) = lock(&self.files).get(&id) {
            return Ok(bytes.clone());
        }
        let VirtualRoot::Package(spec) = id.root() else {
            return Err(FileError::Other(Some("not a package file".into())));
        };
        let bytes = self.root(spec)?.load(id.vpath())?;
        lock(&self.files).insert(id, bytes.clone());
        Ok(bytes)
    }

    fn root(&self, spec: &PackageSpec) -> PackageResult<FsRoot> {
        match &self.store {
            Store::Cache(cache) => cache
                .obtain(spec)
                .ok_or_else(|| PackageError::NotFound(spec.clone())),
            Store::Universe(packages) => packages.obtain(spec),
        }
    }
}

/// Locks a cache. A panic while it was locked cannot leave it inconsistent (inserts are
/// single calls), so a poisoned lock is still usable.
fn lock<T>(mutex: &Mutex<T>) -> std::sync::MutexGuard<'_, T> {
    mutex
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

#[cfg(test)]
mod tests {
    use typst::syntax::{RootedPath, VirtualPath};

    use super::*;

    fn package_file(path: &str) -> FileId {
        let spec: PackageSpec = "@preview/demo:0.1.0".parse().unwrap();
        RootedPath::new(VirtualRoot::Package(spec), VirtualPath::new(path).unwrap()).intern()
    }

    #[test]
    fn reads_packages_from_the_cache() {
        let dir = std::env::temp_dir().join(format!("peertype-packages-{}", std::process::id()));
        let package = dir.join("preview/demo/0.1.0");
        std::fs::create_dir_all(&package).unwrap();
        std::fs::write(package.join("lib.typ"), "#let answer = 42").unwrap();

        let packages = Packages::new(dir.clone(), false);
        let source = packages.source(package_file("lib.typ")).unwrap();
        assert_eq!(source.text(), "#let answer = 42");
        assert!(packages.file(package_file("missing.typ")).is_err());
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn missing_packages_are_not_found_offline() {
        let packages = Packages::new(std::env::temp_dir().join("peertype-no-packages"), false);
        let err = packages.file(package_file("lib.typ")).unwrap_err();
        assert!(matches!(err, FileError::Package(PackageError::NotFound(_))));
    }
}
