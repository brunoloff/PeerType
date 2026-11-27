//! The Typst world over the project's in-memory files, the fonts and the packages.

use std::collections::HashSet;
use std::path::PathBuf;
use std::sync::{Arc, Mutex};

use typst::diag::{FileError, FileResult, PackageError};
use typst::foundations::{Bytes, Datetime, Duration};
use typst::syntax::package::PackageSpec;
use typst::syntax::{FileId, Lines, Source, VirtualRoot};
use typst::text::{Font, FontBook};
use typst::utils::LazyHash;
use typst::{Library, LibraryExt, World};
use typst_ide::IdeWorld;
use typst_kit::datetime::Time;
use typst_kit::fonts::FontStore;
use typst_layout::PagedIntrospector;

use crate::files::Files;
use crate::packages::Packages;
use crate::paths;

/// How a world is set up.
#[derive(Debug, Clone, Default)]
pub struct Options {
    /// Load the fonts installed on this computer, besides Typst's embedded ones.
    pub system_fonts: bool,
    /// Where packages are kept; without it, package imports fail.
    pub package_cache_dir: Option<PathBuf>,
    /// Whether packages missing from the cache may be downloaded.
    pub allow_downloads: bool,
}

/// A project: its files, its main file and what Typst needs around them.
pub struct Project {
    library: LazyHash<Library>,
    fonts: FontStore,
    packages: Option<Packages>,
    time: Time,
    main: FileId,
    pub files: Files,
    /// What the last compile's document answered about itself, where the next starts from.
    pub(crate) known: Option<Arc<PagedIntrospector>>,
    /// The project's files read since this was last taken: a compile's, which files it used.
    read: Mutex<HashSet<FileId>>,
}

impl Project {
    pub fn new(options: &Options) -> Self {
        let mut fonts = FontStore::new();
        fonts.extend(typst_kit::fonts::embedded());
        if options.system_fonts {
            fonts.extend(typst_kit::fonts::system());
        }
        let packages = options
            .package_cache_dir
            .clone()
            .map(|dir| Packages::new(dir, options.allow_downloads));
        Self {
            library: LazyHash::new(Library::default()),
            fonts,
            packages,
            time: Time::system(),
            main: paths::project_file("main.typ").expect("main.typ is a valid path"),
            files: Files::default(),
            known: None,
            read: Mutex::default(),
        }
    }

    pub fn set_main(&mut self, id: FileId) {
        if self.main != id {
            self.known = None;
        }
        self.main = id;
    }

    /// Starts a new compile: `today()` is read again.
    pub fn reset_time(&mut self) {
        self.time.reset();
    }

    /// The UTF-16 position of a byte offset in a file, if the file is text and the offset in
    /// it.
    pub fn utf16_position(&self, id: FileId, byte: usize) -> Option<usize> {
        if let Ok(source) = self.source(id) {
            return source.lines().byte_to_utf16(byte);
        }
        // Spans into other files (a .bib, a .csv) are byte ranges in their bytes.
        let bytes = self.file(id).ok()?;
        let text = std::str::from_utf8(&bytes).ok()?;
        Lines::new(text).byte_to_utf16(byte)
    }

    /// The project's files read since the last call (taking them), by id.
    pub(crate) fn take_read(&self) -> HashSet<FileId> {
        std::mem::take(&mut *self.read.lock().unwrap_or_else(|p| p.into_inner()))
    }

    fn note_read(&self, id: FileId) {
        self.read
            .lock()
            .unwrap_or_else(|p| p.into_inner())
            .insert(id);
    }

    fn packages(&self, spec: &PackageSpec) -> FileResult<&Packages> {
        self.packages
            .as_ref()
            .ok_or_else(|| FileError::Package(PackageError::NotFound(spec.clone())))
    }
}

impl World for Project {
    fn library(&self) -> &LazyHash<Library> {
        &self.library
    }

    fn book(&self) -> &LazyHash<FontBook> {
        self.fonts.book()
    }

    fn main(&self) -> FileId {
        self.main
    }

    fn source(&self, id: FileId) -> FileResult<Source> {
        match id.root() {
            VirtualRoot::Project => {
                self.note_read(id);
                self.files.source(id)
            }
            VirtualRoot::Package(spec) => self.packages(spec)?.source(id),
        }
    }

    fn file(&self, id: FileId) -> FileResult<Bytes> {
        match id.root() {
            VirtualRoot::Project => {
                self.note_read(id);
                self.files.file(id)
            }
            VirtualRoot::Package(spec) => self.packages(spec)?.file(id),
        }
    }

    fn font(&self, index: usize) -> Option<Font> {
        self.fonts.font(index)
    }

    fn today(&self, offset: Option<Duration>) -> Option<Datetime> {
        self.time.today(offset)
    }
}

impl IdeWorld for Project {
    fn upcast(&self) -> &dyn World {
        self
    }

    fn files(&self) -> Vec<FileId> {
        self.files.ids()
    }
}
