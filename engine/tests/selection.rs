//! Selections drawn on the pages, and the source under a point on them.

use peertype_typst::compile::compile;
use peertype_typst::glyphs::Sources;
use peertype_typst::hit::position_at;
use peertype_typst::paths::project_file;
use peertype_typst::selection::{Area, selection};
use peertype_typst::world::{Options, Project};
use typst::syntax::Source;
use typst_layout::PagedDocument;

const PARAGRAPH: &str = "#set page(width: 8cm, height: auto, margin: 1cm)\n\
    #set par(justify: true)\n\
    These words run over several lines of the page, so that a selection in the middle of \
    them has a first line, lines between and a last line.";

fn compiled(main: &str) -> (PagedDocument, Source) {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    let compiled = compile(&mut project).expect("the main file exists");
    let source = compiled.sources["main.typ"].clone();
    (compiled.document.expect("compiling succeeds"), source)
}

fn areas(main: &str, from: &str, to: &str) -> Vec<Area> {
    let (document, source) = compiled(main);
    let start = main.find(from).unwrap();
    let end = main.find(to).unwrap() + to.len();
    selection(&document, &source, start..end)
}

#[test]
fn an_empty_selection_shows_nothing() {
    let (document, source) = compiled(PARAGRAPH);
    assert!(selection(&document, &source, 100..100).is_empty());
}

#[test]
fn a_selection_on_one_line_covers_just_its_text() {
    let found = areas(PARAGRAPH, "words", "run");
    assert_eq!(found.len(), 1, "{found:?}");
    assert!(found[0].width > 10.0 && found[0].width < 60.0, "{found:?}");
}

#[test]
fn a_selection_over_lines_covers_the_full_width_between() {
    let found = areas(PARAGRAPH, "lines of", "a last");
    assert_eq!(found.len(), 3, "{found:?}");
    let (first, middle, last) = (found[0], found[1], found[2]);
    // The first line runs to the right edge, the middle is full width, the last starts left.
    assert!((first.x + first.width - (middle.x + middle.width)).abs() < 0.01);
    assert!((middle.x - last.x).abs() < 0.01);
    assert!(first.x > middle.x);
    assert!(last.width < middle.width);
    // They stack without gaps or overlaps.
    assert!((first.y + first.height - middle.y).abs() < 0.01);
    assert!((middle.y + middle.height - last.y).abs() < 0.01);
}

#[test]
fn a_selection_over_a_page_break_fills_both_pages() {
    let main = "First page text\n#pagebreak()\nSecond page text";
    let found = areas(main, "page text", "Second");
    let pages: Vec<usize> = found.iter().map(|a| a.page).collect();
    assert!(pages.contains(&0) && pages.contains(&1), "{found:?}");
}

#[test]
fn a_point_finds_the_nearest_source_position() {
    let (document, source) = compiled(PARAGRAPH);
    let mut sources = Sources::new([&source]);
    let words = PARAGRAPH.find("These").unwrap();
    // Left of the first word, in the margin: its start, but not on the text.
    let hit = position_at(&document, &mut sources, 0, 1.0, 35.0).unwrap();
    assert_eq!(hit.byte, words);
    assert!(!hit.exact);
    // On the first word's first letter, nearer its left side.
    let hit = position_at(&document, &mut sources, 0, 29.0, 35.0).unwrap();
    assert!(hit.exact);
    assert_eq!(hit.byte, words);
    assert!(position_at(&document, &mut sources, 5, 0.0, 0.0).is_none());
}
