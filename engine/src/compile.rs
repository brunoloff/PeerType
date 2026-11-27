//! Compiling a project into pages, with its diagnostics mapped to paths and UTF-16 ranges.

use std::collections::HashMap;

use typst::diag::{Severity, SourceDiagnostic, Warned};
use typst::syntax::Source;
use typst::{World, WorldExt};
use typst_layout::PagedDocument;

use crate::error::{Error, Result};
use crate::paths;
use crate::world::Project;

/// How many compiles an unused memoized result survives (as in typst-cli's watch mode).
const CACHE_MAX_AGE: usize = 10;

/// An error or a warning, placed in the project's files.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Diagnostic {
    pub is_error: bool,
    pub message: String,
    /// Hints, joined with "\n".
    pub hints: String,
    /// The file it points into, or "" when it has no place.
    pub path: String,
    /// UTF-16 range in the file.
    pub start: usize,
    pub end: usize,
}

/// The outcome of a compile: the document if it succeeded, and the diagnostics either way.
pub struct Compiled {
    pub document: Option<PagedDocument>,
    pub diagnostics: Vec<Diagnostic>,
    /// The project's text files as they were compiled, by path (sharing their text with the
    /// project), so that places in the document match them even after further edits.
    pub sources: HashMap<String, Source>,
    /// The project's files the compile read (the main file, what it includes, imports, reads
    /// as data or images), by path, in order.
    pub used: Vec<String>,
}

/// Compiles the project's main file.
pub fn compile(project: &mut Project) -> Result<Compiled> {
    let main = project.main();
    if !project.files.contains(main) {
        return Err(Error::not_found(format!(
            "main file {}",
            paths::display(main)
        )));
    }
    project.reset_time();
    project.take_read(); // from here on, what this compile reads
    let known = project.known.take();
    let Warned { output, warnings } = known
        .and_then(|known| crate::relayout::compile_from(&*project, known))
        .unwrap_or_else(|| typst::compile::<PagedDocument>(&*project));
    let mut used: Vec<String> = project
        .take_read()
        .into_iter()
        .map(paths::display)
        .collect();
    used.sort();
    typst::comemo::evict(CACHE_MAX_AGE);
    if let Ok(document) = &output {
        project.known = Some(document.introspector().clone());
    }

    let (document, errors) = match output {
        Ok(document) => (Some(document), Vec::new()),
        Err(errors) => (None, errors.to_vec()),
    };
    let diagnostics = errors
        .iter()
        .chain(&warnings)
        .map(|diag| diagnostic(project, diag))
        .collect();
    let sources = project
        .files
        .sources()
        .map(|source| (paths::display(source.id()), source.clone()))
        .collect();
    Ok(Compiled {
        document,
        diagnostics,
        sources,
        used,
    })
}

fn diagnostic(project: &Project, diag: &SourceDiagnostic) -> Diagnostic {
    let hints: Vec<&str> = diag.hints.iter().map(|hint| hint.v.as_str()).collect();
    let (path, start, end) = place(project, diag);
    Diagnostic {
        is_error: diag.severity == Severity::Error,
        message: diag.message.to_string(),
        hints: hints.join("\n"),
        path,
        start,
        end,
    }
}

/// Where a diagnostic points: its file and UTF-16 range, or ("", 0, 0) when it has no place.
fn place(project: &Project, diag: &SourceDiagnostic) -> (String, usize, usize) {
    let (Some(id), Some(range)) = (diag.span.id(), project.range(diag.span)) else {
        return (String::new(), 0, 0);
    };
    let start = project.utf16_position(id, range.start);
    let end = project.utf16_position(id, range.end);
    match (start, end) {
        (Some(start), Some(end)) => (paths::display(id), start, end),
        _ => (paths::display(id), 0, 0),
    }
}
