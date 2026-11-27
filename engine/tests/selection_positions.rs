//! Selections drawn on the pages for ranges between all kinds of places (CU-10, PG-07, PG-08).

mod common;

use common::{Doc, RICH, at, boundaries_in, rich};
use peertype_typst::caret::Caret;
use peertype_typst::selection::Area;

/// Whether a point is inside one of the areas, on a page.
fn covers(areas: &[Area], page: usize, x: f64, y: f64) -> bool {
    areas.iter().any(|a| {
        a.page == page && a.x <= x && x <= a.x + a.width && a.y <= y && y <= a.y + a.height
    })
}

fn middle(caret: &Caret) -> f64 {
    caret.top + caret.height / 2.0
}

/// A range's areas cover the text just after its start's caret and just before its end's.
fn check_ends(doc: &Doc, from: usize, to: usize) {
    let areas = doc.selection("main.typ", from..to);
    let (start, end) = (doc.one("main.typ", from), doc.one("main.typ", to));
    assert!(!areas.is_empty(), "{from}..{to}");
    assert!(
        covers(&areas, start.page, start.x + 0.2, middle(&start)),
        "{from}..{to}: {start:?} not in {areas:?}"
    );
    assert!(
        covers(&areas, end.page, end.x - 0.2, middle(&end)),
        "{from}..{to}: {end:?} not in {areas:?}"
    );
    assert!(areas.len() <= 3 * (end.page - start.page + 1), "{areas:?}");
}

/// Exact places of the line, at least a letter apart from the next.
fn places(doc: &Doc, line: &str) -> Vec<usize> {
    let start = at(RICH, line);
    let mut out: Vec<usize> = Vec::new();
    for cursor in boundaries_in(RICH, &(start..start + line.len())) {
        let caret = doc.one("main.typ", cursor);
        let apart = out
            .last()
            .is_none_or(|&last| caret.x > doc.one("main.typ", last).x + 0.5);
        if caret.exact && apart {
            out.push(cursor);
        }
    }
    out
}

#[test]
fn selections_within_a_line_cover_the_carets_of_their_ends() {
    let doc = rich();
    for line in [
        "Plain text with *strong words*, _emph words_ and `raw code` here.",
        "A line with ünïcödé — and 😀 emoji.",
        "the docs], #link(<intro>)[back] and https://example.org now.",
    ] {
        let all = places(&doc, line);
        for (i, &from) in all.iter().enumerate() {
            for &to in all.iter().skip(i + 1).step_by(3) {
                check_ends(&doc, from, to);
            }
        }
    }
}

/// (from, to): ranges over lines, pages, the included file and equations.
const RANGES: &[(&str, &str)] = &[
    ("Plain", "emoji."),
    ("text with", "second"),
    ("first item", "numbered one"),
    ("See", "After space."),
    ("Inline", "Box"),
    ("Intro", "Final"),
    ("a/b", "math."),
    ("A caption", "Final"),
];

#[test]
fn selections_over_lines_and_pages_cover_their_ends_and_every_page_between() {
    let doc = rich();
    for (from, to) in RANGES {
        let (start, end) = (at(RICH, from), at(RICH, to) + to.len());
        check_ends(&doc, start, end);
        let areas = doc.selection("main.typ", start..end);
        let first = doc.one("main.typ", start).page;
        let last = doc.one("main.typ", end).page;
        for page in first..=last {
            assert!(
                areas.iter().any(|a| a.page == page),
                "{from}..{to}: page {page}"
            );
        }
        assert!(
            areas.iter().all(|a| a.width >= 0.0 && a.height > 0.0),
            "{areas:?}"
        );
    }
}

#[test]
fn the_included_file_is_selected_in_its_own_file() {
    let doc = rich();
    let all = doc.selection("chapter.typ", 0..common::CHAPTER.len());
    assert!(
        !all.is_empty() && all.iter().all(|a| a.page == 1),
        "{all:?}"
    );
    // In the main file, the include itself selects nothing of the chapter's text.
    let include = at(RICH, "#include");
    let line = include..include + "#include \"chapter.typ\"".len();
    assert!(doc.selection("main.typ", line).is_empty());
}

#[test]
fn empty_reversed_and_outside_ranges_select_nothing_or_what_is_there() {
    let doc = rich();
    let plain = at(RICH, "Plain");
    assert!(doc.selection("main.typ", plain..plain).is_empty());
    assert!(doc.selection("main.typ", plain + 3..plain).is_empty());
    assert!(
        doc.selection("main.typ", RICH.len()..RICH.len() + 10)
            .is_empty()
    );
    let code = at(RICH, "#set heading");
    assert!(
        doc.selection("main.typ", code..code + 10).is_empty(),
        "code shows nothing"
    );
    // All of the file: every page.
    let all = doc.selection("main.typ", 0..RICH.len());
    assert!(all.iter().any(|a| a.page == 0) && all.iter().any(|a| a.page == 1));
}
