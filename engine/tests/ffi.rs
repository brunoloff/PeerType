//! The C interface, driven as the app drives it.

use std::ffi::{CStr, c_char};
use std::ptr;

use peertype_typst::ffi::*;

const PT_OK: i32 = 0;
const PT_ERR_ARGUMENT: i32 = 1;
const PT_ERR_NOT_FOUND: i32 = 2;
const PT_TAG_COMMENT: i32 = 0;
const PT_TAG_HEADING: i32 = 9;

/// A world with no system fonts, no packages and no network.
fn world() -> *mut PtWorld {
    let options = PtWorldOptions {
        system_fonts: 0,
        package_cache_dir: ptr::null(),
        allow_downloads: 0,
    };
    let world = unsafe { pt_world_new(&options) };
    assert!(!world.is_null());
    world
}

fn set_text(world: *mut PtWorld, path: &CStr, text: &str) -> i32 {
    unsafe { pt_world_set_text(world, path.as_ptr(), text.as_ptr().cast(), text.len()) }
}

fn edit(world: *mut PtWorld, path: &CStr, start: usize, end: usize, text: &str) -> i32 {
    unsafe {
        pt_world_edit(
            world,
            path.as_ptr(),
            start,
            end,
            text.as_ptr().cast(),
            text.len(),
        )
    }
}

fn string(ptr: *const c_char) -> String {
    unsafe { CStr::from_ptr(ptr) }.to_str().unwrap().to_string()
}

fn last_error(world: *mut PtWorld) -> String {
    string(unsafe { pt_world_last_error(world) })
}

fn compile(world: *mut PtWorld) -> *mut PtResult {
    let result = unsafe { pt_world_compile(world) };
    assert!(!result.is_null(), "{}", last_error(world));
    result
}

#[test]
fn edits_recompile_and_only_changed_pages_change_hash() {
    let world = world();
    assert_eq!(
        set_text(world, c"main.typ", "Page one\n#pagebreak()\nPage two"),
        PT_OK
    );
    let before = compile(world);
    assert_eq!(unsafe { pt_result_page_count(before) }, 2);

    // "two" starts at UTF-16 position 27.
    assert_eq!(edit(world, c"main.typ", 27, 30, "2, edited"), PT_OK);
    let after = compile(world);
    assert_eq!(unsafe { pt_result_page_count(after) }, 2);
    unsafe {
        assert_eq!(
            pt_result_page_hash(before, 0),
            pt_result_page_hash(after, 0)
        );
        assert_ne!(
            pt_result_page_hash(before, 1),
            pt_result_page_hash(after, 1)
        );
        assert!((pt_result_page_width(after, 0) - 595.28).abs() < 0.01);
        assert!((pt_result_page_height(after, 1) - 841.89).abs() < 0.01);
        pt_result_free(before);
        pt_result_free(after);
        pt_world_free(world);
    }
}

#[test]
fn bad_paths_and_out_of_range_edits_are_argument_errors() {
    let world = world();
    assert_eq!(set_text(world, c"main.typ", "abc"), PT_OK);
    for path in [c"/abs.typ", c"../up.typ", c"a/../b.typ", c""] {
        assert_eq!(set_text(world, path, "x"), PT_ERR_ARGUMENT, "{path:?}");
    }
    assert!(last_error(world).contains("path"), "{}", last_error(world));
    assert_eq!(edit(world, c"main.typ", 2, 4, "x"), PT_ERR_ARGUMENT);
    assert_eq!(edit(world, c"main.typ", 1, 1, "x"), PT_OK);
    assert_eq!(last_error(world), "", "a success clears the last error");
    assert_eq!(edit(world, c"other.typ", 0, 0, "x"), PT_ERR_NOT_FOUND);
    let invalid = [0xffu8, 0xfe];
    let code = unsafe { pt_world_set_text(world, c"x.typ".as_ptr(), invalid.as_ptr().cast(), 2) };
    assert_eq!(code, PT_ERR_ARGUMENT);
    unsafe {
        assert_eq!(
            pt_world_set_text(world, ptr::null(), ptr::null(), 0),
            PT_ERR_ARGUMENT
        );
        assert_eq!(
            pt_world_set_main(ptr::null_mut(), c"main.typ".as_ptr()),
            PT_ERR_ARGUMENT
        );
        assert_eq!(
            pt_world_remove(world, c"nope.typ".as_ptr()),
            PT_ERR_NOT_FOUND
        );
        assert_eq!(pt_world_remove(world, c"main.typ".as_ptr()), PT_OK);
        assert!(pt_world_compile(world).is_null(), "the main file is gone");
        assert!(last_error(world).contains("main.typ"));
        pt_world_free(world);
    }
}

#[test]
fn error_diagnostics_have_paths_utf16_ranges_and_no_pages() {
    let world = world();
    assert_eq!(set_text(world, c"chapter.typ", "é😀 #nope"), PT_OK);
    assert_eq!(
        set_text(world, c"main.typ", "#include \"chapter.typ\""),
        PT_OK
    );
    let result = compile(world);
    unsafe {
        assert_eq!(pt_result_page_count(result), 0);
        assert!(pt_result_diagnostic_count(result) >= 1);
        assert_eq!(pt_result_diagnostic_severity(result, 0), 0);
        assert!(string(pt_result_diagnostic_message(result, 0)).contains("nope"));
        assert_eq!(string(pt_result_diagnostic_path(result, 0)), "chapter.typ");
        assert_eq!(pt_result_diagnostic_start(result, 0), 5);
        assert_eq!(pt_result_diagnostic_end(result, 0), 9);
        assert_eq!(
            string(pt_result_diagnostic_path(result, 99)),
            "",
            "out of range"
        );
        let (mut data, mut len) = (ptr::null(), 0);
        assert_eq!(
            pt_result_pdf(result, world, &mut data, &mut len),
            PT_ERR_ARGUMENT
        );
        assert!(pt_result_render_page(result, 0, 1.0).is_null());
        pt_result_free(result);
        pt_world_free(world);
    }
}

#[test]
fn renders_and_writes_pdf() {
    let world = world();
    assert_eq!(set_text(world, c"main.typ", "= Title\nSome text."), PT_OK);
    let result = compile(world);
    unsafe {
        let image = pt_result_render_page(result, 0, 2.0);
        assert!(!image.is_null());
        let (width, height) = (pt_image_width(image), pt_image_height(image));
        assert_eq!((width, height), (1191, 1684));
        let data = std::slice::from_raw_parts(pt_image_data(image), (width * height * 4) as usize);
        assert!(
            data.chunks_exact(4)
                .any(|pixel| pixel[..3] != [255, 255, 255])
        );
        pt_image_free(image);
        assert!(
            pt_result_render_page(result, 1, 2.0).is_null(),
            "no second page"
        );

        let (mut pdf, mut len) = (ptr::null(), 0);
        assert_eq!(pt_result_pdf(result, world, &mut pdf, &mut len), PT_OK);
        assert!(std::slice::from_raw_parts(pdf, len).starts_with(b"%PDF"));
        pt_result_free(result);
        pt_world_free(world);
    }
}

#[test]
fn clicks_jump_to_the_source() {
    let world = world();
    assert_eq!(set_text(world, c"main.typ", "ü Hello world"), PT_OK);
    let result = compile(world);
    let (mut path, mut position) = (ptr::null(), 0);
    unsafe {
        // The text starts at the 2.5 cm margin (70.87 pt); its first line is a little lower.
        let code =
            pt_result_jump_from_click(result, world, 0, 100.0, 78.0, &mut path, &mut position);
        assert_eq!(code, PT_OK, "{}", last_error(world));
        assert_eq!(string(path), "main.typ");
        assert!((1..13).contains(&position), "{position}");
        let code = pt_result_jump_from_click(result, world, 0, 5.0, 5.0, &mut path, &mut position);
        assert_eq!(code, PT_ERR_NOT_FOUND, "the margin has no text");
        pt_result_free(result);
        pt_world_free(world);
    }
}

#[test]
fn completes_after_a_hash() {
    let world = world();
    assert_eq!(set_text(world, c"main.typ", "Hello #"), PT_OK);
    unsafe {
        let completions = pt_world_complete(world, ptr::null(), c"main.typ".as_ptr(), 7, 0);
        assert!(!completions.is_null(), "{}", last_error(world));
        assert_eq!(pt_completions_from(completions), 7);
        let count = pt_completions_count(completions);
        assert!(count > 0);
        let labels: Vec<String> = (0..count)
            .map(|i| string(pt_completions_label(completions, i)))
            .collect();
        assert!(labels.iter().any(|label| label == "heading"), "{labels:?}");
        assert!(!string(pt_completions_apply(completions, 0)).is_empty());
        pt_completions_free(completions);

        let out_of_range = pt_world_complete(world, ptr::null(), c"main.typ".as_ptr(), 99, 1);
        assert!(out_of_range.is_null());
        assert!(last_error(world).contains("99"));
        pt_world_free(world);
    }
}

#[test]
fn highlights_headings_and_comments() {
    let text = "// a comment\n= A heading\n";
    unsafe {
        let highlights = pt_highlight(text.as_ptr().cast(), text.len());
        assert!(!highlights.is_null());
        let count = pt_highlights_count(highlights);
        let found: Vec<(usize, usize, i32)> = (0..count)
            .map(|i| {
                let range = (
                    pt_highlights_start(highlights, i),
                    pt_highlights_end(highlights, i),
                );
                (range.0, range.1, pt_highlights_tag(highlights, i))
            })
            .collect();
        assert_eq!(found[0], (0, 12, PT_TAG_COMMENT));
        assert!(
            found
                .iter()
                .any(|&(start, _, tag)| start >= 13 && tag == PT_TAG_HEADING)
        );
        assert!(
            found.windows(2).all(|pair| pair[0].1 <= pair[1].0),
            "in order, no overlaps"
        );
        pt_highlights_free(highlights);
        assert!(pt_highlight(ptr::null(), 3).is_null());
    }
}

#[test]
fn null_objects_are_harmless() {
    unsafe {
        assert_eq!(pt_result_page_count(ptr::null()), 0);
        assert_eq!(string(pt_world_last_error(ptr::null())), "");
        assert!(pt_world_compile(ptr::null_mut()).is_null());
        pt_world_free(ptr::null_mut());
        pt_result_free(ptr::null_mut());
        pt_image_free(ptr::null_mut());
    }
}

fn carets(result: *const PtResult, path: &CStr, position: usize) -> Vec<PtCaret> {
    let count = unsafe { pt_result_carets(result, path.as_ptr(), position, ptr::null_mut(), 0) };
    let mut out = Vec::with_capacity(count);
    let written =
        unsafe { pt_result_carets(result, path.as_ptr(), position, out.as_mut_ptr(), count) };
    assert_eq!(written, count);
    unsafe { out.set_len(count) };
    out
}

#[test]
fn carets_use_utf16_positions_in_the_text_as_compiled() {
    let world = world();
    let main = c"main.typ";
    assert_eq!(set_text(world, main, "😀 ab"), PT_OK);
    let result = compile(world);
    // "😀" is two UTF-16 units: 3 is before "a", 4 between "a" and "b".
    let a = carets(result, main, 3);
    let b = carets(result, main, 4);
    assert_eq!((a.len(), b.len()), (1, 1));
    assert!(b[0].x > a[0].x && a[0].exact == 1);
    // Edits after the compile do not move the result's carets.
    assert_eq!(edit(world, main, 0, 0, "Long text first "), PT_OK);
    assert_eq!(carets(result, main, 4)[0].x, b[0].x);
    assert!(carets(result, c"other.typ", 0).is_empty());
    assert!(carets(result, main, 999).is_empty());
    assert_eq!(
        unsafe { pt_result_carets(ptr::null(), main.as_ptr(), 0, ptr::null_mut(), 0) },
        0
    );
    unsafe { pt_result_free(result) };
    unsafe { pt_world_free(world) };
}

#[test]
fn selections_and_points_use_utf16_positions() {
    let world = world();
    let main = c"main.typ";
    assert_eq!(set_text(world, main, "😀 ab cd"), PT_OK);
    let result = compile(world);
    let count = unsafe { pt_result_selection(result, main.as_ptr(), 3, 5, ptr::null_mut(), 0) };
    assert_eq!(count, 1); // "ab", after the two UTF-16 units of "😀" and a space
    let mut area = PtArea {
        page: 9,
        x: 0.0,
        y: 0.0,
        width: 0.0,
        height: 0.0,
    };
    assert_eq!(
        unsafe { pt_result_selection(result, main.as_ptr(), 3, 5, &mut area, 1) },
        1
    );
    assert_eq!(area.page, 0);
    let (mut path, mut position, mut exact) = (ptr::null(), 0usize, 0);
    let x = area.x + 1.0; // on "a", nearer its left side
    let y = area.y + area.height / 2.0;
    let status =
        unsafe { pt_result_position_at(result, 0, x, y, &mut path, &mut position, &mut exact) };
    assert_eq!(status, PT_OK);
    assert_eq!((string(path).as_str(), position, exact), ("main.typ", 3, 1));
    let status =
        unsafe { pt_result_position_at(result, 7, x, y, &mut path, &mut position, &mut exact) };
    assert_eq!(status, PT_ERR_NOT_FOUND);
    unsafe { pt_result_free(result) };
    unsafe { pt_world_free(world) };
}

#[test]
fn formatting_works_in_utf16_positions() {
    let text = "😀 word";
    let mut styles = PtStyles::default();
    assert_eq!(
        unsafe { pt_format_styles(text.as_ptr().cast(), text.len(), 4, &mut styles) },
        PT_OK
    );
    assert_eq!((styles.mode, styles.bold), (0, 0));
    // "word" is UTF-16 3..7 ("😀" is two units).
    let edit = unsafe { pt_format_apply(text.as_ptr().cast(), text.len(), 3, 7, 0, 0) };
    assert!(!edit.is_null());
    let (mut start, mut end) = (0usize, 0usize);
    assert_eq!(unsafe { pt_edit_range(edit, &mut start, &mut end) }, PT_OK);
    assert_eq!((start, end), (3, 7));
    assert_eq!(string(unsafe { pt_edit_text(edit) }), "*word*");
    assert_eq!(
        unsafe { pt_edit_selection(edit, &mut start, &mut end) },
        PT_OK
    );
    assert_eq!((start, end), (4, 8));
    unsafe { pt_edit_free(edit) };
    // In code, nothing to do.
    let code = "#let x = 1";
    assert!(unsafe { pt_format_apply(code.as_ptr().cast(), code.len(), 6, 6, 0, 0) }.is_null());
}
