//! The C interface's places at every UTF-16 position of the rich fixture, the included file too:
//! the same as the engine's own, in UTF-16 (CU-02, CU-10, ML-01, LK-01, LK-06, FM-06, CP-13).

mod common;

use std::ffi::{CStr, CString};
use std::ptr;

use common::{CHAPTER, Doc, RICH, rich};
use peertype_typst::ffi::*;
use peertype_typst::format::styles_at;

const PT_OK: i32 = 0;
const PT_ERR_NOT_FOUND: i32 = 2;

/// A world with the fixture's files, compiled.
fn compiled() -> (*mut PtWorld, *mut PtResult) {
    let options = PtWorldOptions {
        system_fonts: 0,
        package_cache_dir: ptr::null(),
        allow_downloads: 0,
    };
    // SAFETY: valid options; the texts are valid buffers.
    unsafe {
        let world = pt_world_new(&options);
        for (path, text) in [(c"chapter.typ", CHAPTER), (c"main.typ", RICH)] {
            let set = pt_world_set_text(world, path.as_ptr(), text.as_ptr().cast(), text.len());
            assert_eq!(set, PT_OK);
        }
        let result = pt_world_compile(world);
        assert!(!result.is_null());
        (world, result)
    }
}

fn free((world, result): (*mut PtWorld, *mut PtResult)) {
    // SAFETY: both came from `compiled` and are not used afterwards.
    unsafe {
        pt_result_free(result);
        pt_world_free(world);
    }
}

fn byte_of(doc: &Doc, path: &str, position: usize) -> Option<usize> {
    doc.source(path).lines().utf16_to_byte(position)
}

fn c_carets(result: *const PtResult, path: &CStr, position: usize) -> Vec<(usize, f64, bool)> {
    let mut out: Vec<PtCaret> = Vec::with_capacity(32);
    // SAFETY: room for 32 carets, the most there are.
    let count = unsafe { pt_result_carets(result, path.as_ptr(), position, out.as_mut_ptr(), 32) };
    // SAFETY: `count` carets were written.
    unsafe { out.set_len(count.min(32)) };
    out.iter().map(|c| (c.page, c.x, c.exact == 1)).collect()
}

#[test]
fn carets_at_every_utf16_position_are_the_engines() {
    let doc = rich();
    let handles = compiled();
    for (path, c_path) in [("main.typ", c"main.typ"), ("chapter.typ", c"chapter.typ")] {
        let length = doc.source(path).text().encode_utf16().count();
        for position in 0..=length + 1 {
            let expected: Vec<(usize, f64, bool)> = byte_of(&doc, path, position)
                .map(|byte| doc.carets(path, byte))
                .unwrap_or_default()
                .iter()
                .map(|c| (c.page, c.x, c.exact))
                .collect();
            assert_eq!(
                c_carets(handles.1, c_path, position),
                expected,
                "{path}@{position}"
            );
        }
    }
    free(handles);
}

fn c_selection(result: *const PtResult, from: usize, to: usize) -> usize {
    let main = c"main.typ";
    // SAFETY: a count only.
    unsafe { pt_result_selection(result, main.as_ptr(), from, to, ptr::null_mut(), 0) }
}

#[test]
fn selections_from_every_utf16_position_are_the_engines() {
    let doc = rich();
    let handles = compiled();
    let length = RICH.encode_utf16().count();
    for from in (0..=length).step_by(3) {
        for to in [from + 1, from + 7, from + 40, length + 5] {
            let expected = match (
                byte_of(&doc, "main.typ", from),
                byte_of(&doc, "main.typ", to),
            ) {
                (Some(a), Some(b)) => doc.selection("main.typ", a..b).len(),
                _ => 0,
            };
            assert_eq!(c_selection(handles.1, from, to), expected, "{from}..{to}");
        }
    }
    free(handles);
}

#[test]
fn equations_at_every_utf16_position_are_the_engines() {
    let doc = rich();
    let handles = compiled();
    let source = doc.source("main.typ");
    let utf16 = |byte: usize| source.lines().byte_to_utf16(byte).unwrap();
    for position in 0..=RICH.encode_utf16().count() {
        let byte = byte_of(&doc, "main.typ", position).unwrap();
        let (mut start, mut end, mut block) = (0, 0, 0);
        let main = c"main.typ".as_ptr();
        // SAFETY: valid out pointers.
        let status = unsafe {
            pt_result_equation_at(handles.1, main, position, &mut start, &mut end, &mut block)
        };
        match peertype_typst::equation::equation_at(source, byte) {
            Some(e) => assert_eq!(
                (status, start, end, block == 1),
                (PT_OK, utf16(e.range.start), utf16(e.range.end), e.block),
                "@{position}"
            ),
            None => assert_eq!(status, PT_ERR_NOT_FOUND, "@{position}"),
        }
    }
    free(handles);
}

/// pt_result_link_at's link at a UTF-16 position, or its status.
fn c_link(result: *const PtResult, position: usize) -> Result<[usize; 6], i32> {
    let mut link = PtLink {
        start: 0,
        end: 0,
        target_start: 0,
        target_end: 0,
        body_start: 0,
        body_end: 0,
        has_body: 0,
    };
    // SAFETY: a valid out pointer.
    let status = unsafe { pt_result_link_at(result, c"main.typ".as_ptr(), position, &mut link) };
    let found = [
        link.start,
        link.end,
        link.target_start,
        link.target_end,
        link.body_start,
        link.body_end,
    ];
    (status == PT_OK).then_some(found).ok_or(status)
}

#[test]
fn links_at_every_utf16_position_are_the_engines() {
    let doc = rich();
    let handles = compiled();
    let source = doc.source("main.typ");
    let utf16 = |byte: usize| source.lines().byte_to_utf16(byte).unwrap();
    for position in 0..=RICH.encode_utf16().count() {
        let byte = byte_of(&doc, "main.typ", position).unwrap();
        let expected = peertype_typst::link::link_at(source, byte).map(|l| {
            let body = l.body.unwrap_or(l.target.end..l.target.end);
            [
                l.range.start,
                l.range.end,
                l.target.start,
                l.target.end,
                body.start,
                body.end,
            ]
            .map(utf16)
        });
        assert_eq!(c_link(handles.1, position).ok(), expected, "@{position}");
    }
    free(handles);
}

#[test]
fn label_places_name_the_file_and_utf16_position() {
    let doc = rich();
    let handles = compiled();
    for name in ["intro", "pic", "eq"] {
        let (mut path, mut position) = (ptr::null(), 0);
        let name_c = CString::new(name).unwrap();
        // SAFETY: valid out pointers; the path is owned by the result.
        let status =
            unsafe { pt_result_label_place(handles.1, name_c.as_ptr(), &mut path, &mut position) };
        assert_eq!(status, PT_OK, "{name}");
        // SAFETY: a NUL-terminated string owned by the result, which is still alive.
        let path = unsafe { CStr::from_ptr(path) }
            .to_str()
            .unwrap()
            .to_string();
        let (file, byte) =
            peertype_typst::label_place::label_place(&doc.document, &doc.sources, name).unwrap();
        let utf16 = doc.source(&file).lines().byte_to_utf16(byte).unwrap();
        assert_eq!((path, position), (file, utf16), "{name}");
    }
    let (mut path, mut position) = (ptr::null(), 0);
    // SAFETY: valid out pointers.
    let status =
        unsafe { pt_result_label_place(handles.1, c"none".as_ptr(), &mut path, &mut position) };
    assert_eq!(status, PT_ERR_NOT_FOUND);
    free(handles);
}

#[test]
fn styles_at_every_utf16_position_are_the_engines() {
    let source = typst::syntax::Source::detached(RICH);
    for position in 0..=RICH.encode_utf16().count() {
        let mut out = PtStyles::default();
        // SAFETY: a valid buffer and out pointer.
        let status =
            unsafe { pt_format_styles(RICH.as_ptr().cast(), RICH.len(), position, &mut out) };
        assert_eq!(status, PT_OK, "@{position}");
        let byte = source.lines().utf16_to_byte(position).unwrap();
        let styles = styles_at(RICH, byte);
        let got = (
            out.bold == 1,
            out.italic == 1,
            out.code == 1,
            out.math == 1,
            out.link == 1,
        );
        let want = (
            styles.bold,
            styles.italic,
            styles.code,
            styles.math,
            styles.link,
        );
        assert_eq!(got, want, "@{position}");
        assert_eq!(
            (out.heading as usize, out.list as u8),
            (styles.heading, styles.list)
        );
    }
}
