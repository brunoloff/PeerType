//! Compile results: pages, diagnostics, jumps from clicks and PDF.

use std::collections::HashMap;
use std::ffi::{CString, c_char, c_int};
use std::sync::{Mutex, OnceLock};

use typst::syntax::Source;
use typst_layout::PagedDocument;
use typst_pdf::PdfOptions;

use super::{PtWorld, c_string, free, into_raw, path_arg, query, status, write_out};
use crate::compile::{self, Compiled, Diagnostic};
use crate::error::{Error, Result};
use crate::glyphs::Indexes;
use crate::{caret, ide, paths, render};

/// A page's size in points and hash, worked out once per compile.
struct PageInfo {
    width: f64,
    height: f64,
    hash: u64,
}

/// A diagnostic with its strings ready for C.
struct CDiagnostic {
    is_error: bool,
    message: CString,
    hints: CString,
    path: CString,
    start: usize,
    end: usize,
}

/// PtResult: a compile's document and diagnostics, and what was asked of them since.
pub struct PtResult {
    pub(crate) document: Option<PagedDocument>,
    pages: Vec<PageInfo>,
    diagnostics: Vec<CDiagnostic>,
    pdf: OnceLock<std::result::Result<Vec<u8>, String>>,
    /// Paths handed out by jumps, kept as long as the result.
    jump_paths: Mutex<HashMap<String, CString>>,
    /// The text files as compiled, by path.
    pub(crate) sources: HashMap<String, Source>,
    /// Their syntax nodes by span, made as carets, selections and clicks need them.
    pub(crate) indexes: Indexes,
    /// The project's files the compile read, by path.
    used: Vec<String>,
}

impl PtResult {
    fn new(compiled: Compiled) -> Self {
        let pages = compiled
            .document
            .iter()
            .flat_map(|document| document.pages());
        let pages = pages
            .map(|page| PageInfo {
                width: page.frame.width().to_pt(),
                height: page.frame.height().to_pt(),
                hash: render::page_hash(page),
            })
            .collect();
        let diagnostics = compiled.diagnostics.iter().map(c_diagnostic).collect();
        Self {
            document: compiled.document,
            pages,
            diagnostics,
            pdf: OnceLock::new(),
            jump_paths: Mutex::default(),
            sources: compiled.sources,
            indexes: Indexes::default(),
            used: compiled.used,
        }
    }

    pub(crate) fn document(&self) -> Result<&PagedDocument> {
        self.document
            .as_ref()
            .ok_or_else(|| Error::argument("compiling failed: no document"))
    }

    /// A C string for a path, owned by the result.
    pub(crate) fn keep_path(&self, path: String) -> *const c_char {
        let mut paths = self
            .jump_paths
            .lock()
            .unwrap_or_else(|poisoned| poisoned.into_inner());
        // The CString's buffer stays put when the map moves it, so the pointer stays valid.
        paths
            .entry(path)
            .or_insert_with_key(|path| c_string(path))
            .as_ptr()
    }
}

fn c_diagnostic(diagnostic: &Diagnostic) -> CDiagnostic {
    CDiagnostic {
        is_error: diagnostic.is_error,
        message: c_string(&diagnostic.message),
        hints: c_string(&diagnostic.hints),
        path: c_string(&diagnostic.path),
        start: diagnostic.start,
        end: diagnostic.end,
    }
}

/// # Safety
/// `world` is null or a live world.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_world_compile(world: *mut PtWorld) -> *mut PtResult {
    // SAFETY: passed on from the caller.
    let result = unsafe { PtWorld::with(world, |world| compile::compile(&mut world.project)) };
    into_raw(result.map(|compiled| Some(PtResult::new(compiled))))
}

/// # Safety
/// `result` is null or a live result, and `path` null or a NUL-terminated string.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_uses(result: *const PtResult, path: *const c_char) -> c_int {
    // SAFETY: passed on from the caller.
    let path = unsafe { path_arg(path) };
    // SAFETY: passed on from the caller.
    unsafe {
        query(result, 0, |result| {
            let path = paths::display(path.ok()?);
            Some(c_int::from(result.used.contains(&path)))
        })
    }
}

/// # Safety
/// `result` is null or a live result, not used afterwards.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_free(result: *mut PtResult) {
    // SAFETY: passed on from the caller.
    unsafe { free(result) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_page_count(result: *const PtResult) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { query(result, 0, |result| Some(result.pages.len())) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_page_width(result: *const PtResult, page: usize) -> f64 {
    // SAFETY: passed on from the caller.
    unsafe { query(result, 0.0, |result| Some(result.pages.get(page)?.width)) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_page_height(result: *const PtResult, page: usize) -> f64 {
    // SAFETY: passed on from the caller.
    unsafe { query(result, 0.0, |result| Some(result.pages.get(page)?.height)) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_page_hash(result: *const PtResult, page: usize) -> u64 {
    // SAFETY: passed on from the caller.
    unsafe { query(result, 0, |result| Some(result.pages.get(page)?.hash)) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_count(result: *const PtResult) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { query(result, 0, |result| Some(result.diagnostics.len())) }
}

/// Reads a field of a diagnostic.
///
/// # Safety
/// `result` is null or a live result.
unsafe fn diagnostic<R>(
    result: *const PtResult,
    index: usize,
    default: R,
    f: impl FnOnce(&CDiagnostic) -> R,
) -> R {
    // SAFETY: passed on from the caller.
    unsafe {
        query(result, default, |result| {
            result.diagnostics.get(index).map(f)
        })
    }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_severity(
    result: *const PtResult,
    index: usize,
) -> c_int {
    // SAFETY: passed on from the caller; PT_ERROR is 0 and PT_WARNING 1.
    unsafe { diagnostic(result, index, 0, |diag| if diag.is_error { 0 } else { 1 }) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_message(
    result: *const PtResult,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { diagnostic(result, index, c"".as_ptr(), |diag| diag.message.as_ptr()) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_hints(
    result: *const PtResult,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { diagnostic(result, index, c"".as_ptr(), |diag| diag.hints.as_ptr()) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_path(
    result: *const PtResult,
    index: usize,
) -> *const c_char {
    // SAFETY: passed on from the caller.
    unsafe { diagnostic(result, index, c"".as_ptr(), |diag| diag.path.as_ptr()) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_start(
    result: *const PtResult,
    index: usize,
) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { diagnostic(result, index, 0, |diag| diag.start) }
}

/// # Safety
/// `result` is null or a live result.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_diagnostic_end(result: *const PtResult, index: usize) -> usize {
    // SAFETY: passed on from the caller.
    unsafe { diagnostic(result, index, 0, |diag| diag.end) }
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_jump_from_click(
    result: *const PtResult,
    world: *mut PtWorld,
    page: usize,
    x: f64,
    y: f64,
    path: *mut *const c_char,
    position: *mut usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |world| {
            let result = result
                .as_ref()
                .ok_or_else(|| Error::argument("result is null"))?;
            if path.is_null() || position.is_null() {
                return Err(Error::argument("path or position is null"));
            }
            let (found, at) = ide::jump_from_click(&world.project, result.document()?, page, x, y)?;
            write_out(path, result.keep_path(found), "path")?;
            write_out(position, at, "position")
        })
    })
}

/// PtCaret.
#[repr(C)]
pub struct PtCaret {
    pub page: usize,
    pub x: f64,
    pub top: f64,
    pub height: f64,
    pub exact: c_int,
}

/// # Safety
/// `result` is null or a live result, `path` null or a NUL-terminated string, and `out` null
/// or room for `capacity` carets.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_carets(
    result: *const PtResult,
    path: *const c_char,
    position: usize,
    out: *mut PtCaret,
    capacity: usize,
) -> usize {
    // SAFETY: passed on from the caller.
    let id = unsafe { path_arg(path) };
    // SAFETY: passed on from the caller.
    unsafe {
        query(result, 0, |result| {
            let source = result.sources.get(&paths::display(id.ok()?))?;
            let byte = source.lines().utf16_to_byte(position)?;
            let carets = caret::carets_with(
                result.document.as_ref()?,
                source,
                byte,
                Some(&result.indexes),
            );
            if !out.is_null() {
                for (i, found) in carets.iter().take(capacity).enumerate() {
                    out.add(i).write(PtCaret {
                        page: found.page,
                        x: found.x,
                        top: found.top,
                        height: found.height,
                        exact: c_int::from(found.exact),
                    });
                }
            }
            Some(carets.len())
        })
    }
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_pdf(
    result: *const PtResult,
    world: *mut PtWorld,
    data: *mut *const u8,
    len: *mut usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    status(unsafe {
        PtWorld::with(world, |_| {
            let result = result
                .as_ref()
                .ok_or_else(|| Error::argument("result is null"))?;
            if data.is_null() || len.is_null() {
                return Err(Error::argument("data or len is null"));
            }
            let pdf = result.pdf.get_or_init(|| pdf(result)).as_ref();
            let pdf = pdf.map_err(|message| Error::argument(message.clone()))?;
            write_out(data, pdf.as_ptr(), "data")?;
            write_out(len, pdf.len(), "len")
        })
    })
}

/// Writes the PDF, or says why it could not be written.
fn pdf(result: &PtResult) -> std::result::Result<Vec<u8>, String> {
    let document = result.document().map_err(|err| err.to_string())?;
    typst_pdf::pdf(document, &PdfOptions::default()).map_err(|errors| {
        let messages: Vec<&str> = errors.iter().map(|error| error.message.as_str()).collect();
        format!("PDF export failed: {}", messages.join("; "))
    })
}
