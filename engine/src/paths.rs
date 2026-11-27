//! Project paths: checking the paths the app passes, and naming files in diagnostics.

use typst::syntax::{FileId, RootedPath, VirtualPath, VirtualRoot};

use crate::error::{Error, Result};

/// The file id of a project-relative path such as "chapters/intro.typ".
///
/// Refuses what could point outside the project or is ambiguous: empty paths, absolute paths,
/// "..", backslashes and empty or "." segments (so that each file has a single spelling).
pub fn project_file(path: &str) -> Result<FileId> {
    if path.is_empty() {
        return Err(Error::argument("empty path"));
    }
    if path.starts_with('/') {
        return Err(Error::argument(format!("absolute path {path:?}")));
    }
    let bad_segment = path
        .split('/')
        .any(|segment| matches!(segment, "" | "." | ".."));
    if bad_segment || path.contains('\\') {
        return Err(Error::argument(format!("invalid path {path:?}")));
    }
    let vpath = VirtualPath::new(path)
        .map_err(|err| Error::argument(format!("invalid path {path:?}: {err}")))?;
    Ok(RootedPath::new(VirtualRoot::Project, vpath).intern())
}

/// How a file is named to the app: project-relative for project files, and with the
/// package's name ("@preview/name:1.0.0/lib.typ") for files of packages.
pub fn display(id: FileId) -> String {
    let vpath = id.vpath();
    match id.root() {
        VirtualRoot::Project => vpath.get_without_slash().to_string(),
        VirtualRoot::Package(spec) => format!("{spec}{}", vpath.get_with_slash()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn accepts_relative_paths() {
        let id = project_file("chapters/intro.typ").unwrap();
        assert_eq!(display(id), "chapters/intro.typ");
        assert_eq!(project_file("chapters/intro.typ").unwrap(), id);
    }

    #[test]
    fn refuses_escaping_or_ambiguous_paths() {
        for path in [
            "",
            "/etc/passwd",
            "../x.typ",
            "a/../b.typ",
            "a//b",
            "./a",
            "a\\b",
        ] {
            assert!(
                matches!(project_file(path), Err(Error::Argument(_))),
                "{path:?}"
            );
        }
    }
}
