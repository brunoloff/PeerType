//! The project's files, kept in memory: text files as parsed sources (kept across edits, so
//! that Typst reparses only what an edit touches) and binary files as bytes.

use std::collections::HashMap;
use std::path::PathBuf;

use typst::diag::{FileError, FileResult};
use typst::foundations::Bytes;
use typst::syntax::{FileId, Source};

use crate::error::{Error, Result};
use crate::paths;

enum File {
    Text(Source),
    Bytes(Bytes),
}

/// The project's files by id.
#[derive(Default)]
pub struct Files {
    files: HashMap<FileId, File>,
}

impl Files {
    /// Sets a text file's contents, reparsing only what changed if it already was text.
    pub fn set_text(&mut self, id: FileId, text: &str) {
        match self.files.get_mut(&id) {
            Some(File::Text(source)) => {
                source.replace(text);
            }
            _ => {
                self.files
                    .insert(id, File::Text(Source::new(id, text.to_string())));
            }
        }
    }

    /// Replaces the UTF-16 range [start, end) of a text file.
    pub fn edit(&mut self, id: FileId, start: usize, end: usize, text: &str) -> Result<()> {
        let source = match self.files.get_mut(&id) {
            Some(File::Text(source)) => source,
            Some(File::Bytes(_)) => {
                return Err(Error::argument(format!(
                    "{} is not a text file",
                    paths::display(id)
                )));
            }
            None => return Err(Error::not_found(paths::display(id))),
        };
        let lines = source.lines();
        let range = match (lines.utf16_to_byte(start), lines.utf16_to_byte(end)) {
            (Some(start_byte), Some(end_byte)) if start <= end => start_byte..end_byte,
            _ => {
                let len = lines.len_utf16();
                return Err(Error::argument(format!(
                    "range {start}..{end} outside 0..{len}"
                )));
            }
        };
        source.edit(range, text);
        Ok(())
    }

    pub fn set_bytes(&mut self, id: FileId, data: Bytes) {
        self.files.insert(id, File::Bytes(data));
    }

    /// Removes a file, saying whether it was there.
    pub fn remove(&mut self, id: FileId) -> bool {
        self.files.remove(&id).is_some()
    }

    pub fn contains(&self, id: FileId) -> bool {
        self.files.contains_key(&id)
    }

    pub fn ids(&self) -> Vec<FileId> {
        self.files.keys().copied().collect()
    }

    /// A text file's source, or a binary file's bytes decoded as one (a .typ file given as
    /// bytes).
    pub fn source(&self, id: FileId) -> FileResult<Source> {
        match self.files.get(&id) {
            Some(File::Text(source)) => Ok(source.clone()),
            Some(File::Bytes(bytes)) => {
                let text = std::str::from_utf8(bytes).map_err(|_| FileError::InvalidUtf8)?;
                Ok(Source::new(id, text.to_string()))
            }
            None => Err(not_found(id)),
        }
    }

    /// The text files' sources (sharing their text, so cheap to keep).
    pub fn sources(&self) -> impl Iterator<Item = &Source> {
        self.files.values().filter_map(|file| match file {
            File::Text(source) => Some(source),
            File::Bytes(_) => None,
        })
    }

    /// A file's bytes, whichever kind it is.
    pub fn file(&self, id: FileId) -> FileResult<Bytes> {
        match self.files.get(&id) {
            Some(File::Text(source)) => Ok(Bytes::from_string(source.text().to_string())),
            Some(File::Bytes(bytes)) => Ok(bytes.clone()),
            None => Err(not_found(id)),
        }
    }
}

fn not_found(id: FileId) -> FileError {
    FileError::NotFound(PathBuf::from(paths::display(id)))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn id(path: &str) -> FileId {
        paths::project_file(path).unwrap()
    }

    #[test]
    fn edits_use_utf16_positions() {
        let mut files = Files::default();
        files.set_text(id("a.typ"), "é😀x");
        // "é" is 1 UTF-16 unit, "😀" is 2: x is at 3.
        files.edit(id("a.typ"), 3, 4, "y").unwrap();
        assert_eq!(files.source(id("a.typ")).unwrap().text(), "é😀y");
    }

    #[test]
    fn edits_out_of_range_or_of_missing_files_fail() {
        let mut files = Files::default();
        files.set_text(id("a.typ"), "abc");
        assert!(matches!(
            files.edit(id("a.typ"), 2, 9, ""),
            Err(Error::Argument(_))
        ));
        assert!(matches!(
            files.edit(id("a.typ"), 2, 1, ""),
            Err(Error::Argument(_))
        ));
        assert!(matches!(
            files.edit(id("b.typ"), 0, 0, ""),
            Err(Error::NotFound(_))
        ));
    }

    #[test]
    fn bytes_and_text_are_interchangeable_for_reading() {
        let mut files = Files::default();
        files.set_bytes(id("b.typ"), Bytes::new(b"= Hi".to_vec()));
        assert_eq!(files.source(id("b.typ")).unwrap().text(), "= Hi");
        files.set_text(id("b.typ"), "x");
        assert_eq!(&*files.file(id("b.typ")).unwrap(), b"x");
        assert!(files.remove(id("b.typ")));
        assert!(files.source(id("b.typ")).is_err());
    }
}
