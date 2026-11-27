//! The source under a point on the pages (CU-06, PG-08): a click at a caret gives its place back.

mod common;

use common::{Doc, boundaries_in, rich, text_leaves};
use peertype_typst::glyphs::{Sources, glyphs};

/// Places inside one glyph that shows several characters (a ligature like "fi"): a click there
/// gives the glyph's start or end instead.
fn inside_a_cluster(doc: &Doc, path: &str, page: usize, cursor: usize) -> bool {
    let mut sources = Sources::new(doc.sources.values());
    let frame = &doc.document.pages()[page].frame;
    glyphs(frame, &mut sources).iter().any(|g| {
        peertype_typst::paths::display(g.file) == path
            && g.text
            && g.bytes.start < cursor
            && cursor < g.bytes.end
    })
}

/// Clicks just right of each exact caret of shown text land where that caret is.
fn check_round_trip(doc: &Doc, path: &str) -> usize {
    let source = doc.source(path);
    let mut checked = 0;
    for leaf in text_leaves(source) {
        for cursor in boundaries_in(source.text(), &leaf.range) {
            let caret = doc.one(path, cursor);
            if !caret.exact || inside_a_cluster(doc, path, caret.page, cursor) {
                continue;
            }
            let y = caret.top + caret.height / 2.0;
            let hit = doc
                .hit(caret.page, caret.x + 0.01, y)
                .unwrap_or_else(|| panic!("{path}@{cursor}: no hit at {caret:?}"));
            assert_eq!(doc.path_of(&hit), path, "{path}@{cursor}");
            let back = doc.one(path, hit.byte);
            // Where fonts differ (raw text), the carets of one place differ in height.
            assert!(
                back.page == caret.page && (back.x - caret.x).abs() < 0.01,
                "{path}@{cursor}: hit {} at {back:?}, not {caret:?}",
                hit.byte
            );
            checked += 1;
        }
    }
    checked
}

#[test]
fn a_click_at_a_caret_gives_its_place_back() {
    let doc = rich();
    assert!(check_round_trip(&doc, "main.typ") > 250);
    assert!(check_round_trip(&doc, "chapter.typ") > 20);
}

#[test]
fn a_click_on_text_is_exact_and_beside_it_is_not() {
    let doc = rich();
    let caret = doc.one("main.typ", common::at(common::RICH, "Plain") + 2);
    let y = caret.top + caret.height / 2.0;
    let on = doc.hit(0, caret.x + 0.5, y).expect("text there");
    assert!(on.exact);
    let width = doc.document.pages()[0].frame.width().to_pt();
    let margin = doc.hit(0, width - 1.0, y).expect("the nearest text");
    assert!(!margin.exact);
    let line_end = common::at(common::RICH, "here.") + 5;
    assert_eq!(margin.byte, line_end, "the end of the line");
    let below = doc.hit(1, 10.0, 5000.0).expect("the last text of the page");
    assert!(!below.exact);
    assert!(doc.hit(7, 0.0, 0.0).is_none(), "no such page");
}

#[test]
fn a_click_on_the_included_file_gives_that_file() {
    let doc = rich();
    let caret = doc.one("chapter.typ", common::at(common::CHAPTER, "text"));
    let hit = doc.hit(caret.page, caret.x + 0.01, caret.top + caret.height / 2.0);
    let hit = hit.expect("text there");
    assert_eq!(doc.path_of(&hit), "chapter.typ");
    assert_eq!(hit.byte, common::at(common::CHAPTER, "text"));
}
