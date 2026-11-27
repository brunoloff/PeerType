//! Selections drawn on the pages, and the source under a point on them.

use std::ffi::{c_char, c_int};

use super::result::PtResult;
use super::{catch, path_arg, query, status, str_arg, write_out};
use crate::error::{Error, Result};
use crate::glyphs::Sources;
use crate::{equation, hit, label_place, link, paths, selection};

/// PtArea.
#[repr(C)]
pub struct PtArea {
    pub page: usize,
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
}

/// # Safety
/// `result` is null or a live result, `path` null or a NUL-terminated string, and `out` null
/// or room for `capacity` areas.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_selection(
    result: *const PtResult,
    path: *const c_char,
    from: usize,
    to: usize,
    out: *mut PtArea,
    capacity: usize,
) -> usize {
    // SAFETY: passed on from the caller.
    let id = unsafe { path_arg(path) };
    // SAFETY: passed on from the caller.
    unsafe {
        query(result, 0, |result| {
            let source = result.sources.get(&paths::display(id.ok()?))?;
            let lines = source.lines();
            let (from, to) = (lines.utf16_to_byte(from)?, lines.utf16_to_byte(to)?);
            let areas = selection::selection_with(
                result.document.as_ref()?,
                source,
                from..to,
                Some(&result.indexes),
            );
            if !out.is_null() {
                for (i, area) in areas.iter().take(capacity).enumerate() {
                    out.add(i).write(PtArea {
                        page: area.page,
                        x: area.x,
                        y: area.y,
                        width: area.width,
                        height: area.height,
                    });
                }
            }
            Some(areas.len())
        })
    }
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_position_at(
    result: *const PtResult,
    page: usize,
    x: f64,
    y: f64,
    path: *mut *const c_char,
    position: *mut usize,
    exact: *mut c_int,
) -> c_int {
    // SAFETY: passed on from the caller.
    let Some(result) = (unsafe { result.as_ref() }) else {
        return status(Err(Error::argument("result is null")));
    };
    status(catch(|| {
        let (found, at, on_text) = position_at(result, page, x, y)?;
        // SAFETY: the caller promises valid out pointers.
        unsafe {
            write_out(path, result.keep_path(found), "path")?;
            write_out(position, at, "position")?;
            write_out(exact, c_int::from(on_text), "exact")
        }
    }))
}

/// The path, UTF-16 position and exactness of the text nearest a point.
fn position_at(result: &PtResult, page: usize, x: f64, y: f64) -> Result<(String, usize, bool)> {
    let not_found = || Error::not_found("no source text on this page");
    let document = result.document()?;
    if !x.is_finite() || !y.is_finite() {
        return Err(Error::argument("the point is not a number"));
    }
    let mut sources = Sources::new(result.sources.values()).with_cache(Some(&result.indexes));
    let found = hit::position_at(document, &mut sources, page, x, y).ok_or_else(not_found)?;
    let source = sources.get(found.file).ok_or_else(not_found)?;
    let at = source
        .lines()
        .byte_to_utf16(found.byte)
        .ok_or_else(not_found)?;
    Ok((paths::display(found.file), at, found.exact))
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_equation_at(
    result: *const PtResult,
    path: *const c_char,
    position: usize,
    start: *mut usize,
    end: *mut usize,
    block: *mut c_int,
) -> c_int {
    // SAFETY: passed on from the caller.
    let Some(result) = (unsafe { result.as_ref() }) else {
        return status(Err(Error::argument("result is null")));
    };
    // SAFETY: passed on from the caller.
    let id = unsafe { path_arg(path) };
    status(catch(|| {
        let not_found = || Error::not_found("no equation there");
        let source = result
            .sources
            .get(&paths::display(id?))
            .ok_or_else(not_found)?;
        let lines = source.lines();
        let byte = lines.utf16_to_byte(position).ok_or_else(not_found)?;
        let found = equation::equation_at(source, byte).ok_or_else(not_found)?;
        let from = lines
            .byte_to_utf16(found.range.start)
            .ok_or_else(not_found)?;
        let to = lines.byte_to_utf16(found.range.end).ok_or_else(not_found)?;
        // SAFETY: the caller promises valid out pointers.
        unsafe {
            write_out(start, from, "start")?;
            write_out(end, to, "end")?;
            write_out(block, c_int::from(found.block), "block")
        }
    }))
}

/// PtLink: UTF-16 positions; body_start and body_end are equal to target_end when has_body is 0.
#[repr(C)]
pub struct PtLink {
    pub start: usize,
    pub end: usize,
    pub target_start: usize,
    pub target_end: usize,
    pub body_start: usize,
    pub body_end: usize,
    pub has_body: c_int,
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_link_at(
    result: *const PtResult,
    path: *const c_char,
    position: usize,
    out: *mut PtLink,
) -> c_int {
    // SAFETY: passed on from the caller.
    let Some(result) = (unsafe { result.as_ref() }) else {
        return status(Err(Error::argument("result is null")));
    };
    // SAFETY: passed on from the caller.
    let id = unsafe { path_arg(path) };
    status(catch(|| {
        let not_found = || Error::not_found("no link there");
        let source = result
            .sources
            .get(&paths::display(id?))
            .ok_or_else(not_found)?;
        let lines = source.lines();
        let utf16 = |byte: usize| lines.byte_to_utf16(byte).ok_or_else(not_found);
        let byte = lines.utf16_to_byte(position).ok_or_else(not_found)?;
        let found = link::link_at(source, byte).ok_or_else(not_found)?;
        let body = found
            .body
            .clone()
            .unwrap_or(found.target.end..found.target.end);
        let link = PtLink {
            start: utf16(found.range.start)?,
            end: utf16(found.range.end)?,
            target_start: utf16(found.target.start)?,
            target_end: utf16(found.target.end)?,
            body_start: utf16(body.start)?,
            body_end: utf16(body.end)?,
            has_body: c_int::from(found.body.is_some()),
        };
        // SAFETY: the caller promises a valid out pointer.
        unsafe { write_out(out, link, "out") }
    }))
}

/// # Safety
/// Pointers are null or valid, as in peertype_typst.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pt_result_label_place(
    result: *const PtResult,
    name: *const c_char,
    path: *mut *const c_char,
    position: *mut usize,
) -> c_int {
    // SAFETY: passed on from the caller.
    let Some(result) = (unsafe { result.as_ref() }) else {
        return status(Err(Error::argument("result is null")));
    };
    // SAFETY: passed on from the caller.
    let name = unsafe { str_arg(name, "name") };
    status(catch(|| {
        let not_found = || Error::not_found("no element has that label");
        let (file, byte) = label_place::label_place(result.document()?, &result.sources, name?)
            .ok_or_else(not_found)?;
        let at = result
            .sources
            .get(&file)
            .and_then(|source| source.lines().byte_to_utf16(byte))
            .ok_or_else(not_found)?;
        // SAFETY: the caller promises valid out pointers.
        unsafe {
            write_out(path, result.keep_path(file), "path")?;
            write_out(position, at, "position")
        }
    }))
}
