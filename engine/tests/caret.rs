//! Where a place in the source shows on the pages.

use peertype_typst::caret::{Caret, carets};
use peertype_typst::compile::compile;
use peertype_typst::paths::project_file;
use peertype_typst::world::{Options, Project};

/// The carets of byte `cursor` in a document whose main file is `main`.
fn carets_at(main: &str, cursor: usize) -> Vec<Caret> {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    let compiled = compile(&mut project).expect("the main file exists");
    let document = compiled.document.expect("compiling succeeds");
    carets(&document, &compiled.sources["main.typ"], cursor)
}

fn one(main: &str, cursor: usize) -> Caret {
    let found = carets_at(main, cursor);
    assert_eq!(found.len(), 1, "{found:?}");
    found[0]
}

#[test]
fn text_places_the_caret_between_characters() {
    let text = "Hello world";
    let xs: Vec<f64> = (0..=text.len()).map(|i| one(text, i).x).collect();
    assert!(xs.windows(2).all(|pair| pair[0] < pair[1]), "{xs:?}");
    let caret = one(text, 3);
    assert!(caret.exact);
    assert_eq!(caret.page, 0);
    assert!(caret.height > 5.0 && caret.height < 20.0, "{caret:?}");
}

#[test]
fn later_lines_are_lower() {
    let main = "First paragraph\n\nSecond";
    assert!(one(main, 20).top > one(main, 2).top);
}

#[test]
fn math_symbols_have_a_caret_on_either_side() {
    let main = "$a times b$";
    let before = one(main, 3); // just before `times`
    let after = one(main, 8); // just after it
    assert!(before.exact && after.exact);
    assert!(after.x > before.x);
}

#[test]
fn code_puts_the_caret_at_the_nearest_text() {
    let main = "Hello #let x = 1\nworld";
    let caret = one(main, 10); // inside `let`
    assert!(!caret.exact);
    assert!((caret.x - one(main, 5).x).abs() < 0.01); // the end of "Hello"
}

#[test]
fn text_shown_twice_gives_two_carets() {
    let main = "#let word = [Twice]\n#word #word";
    assert_eq!(carets_at(main, 15).len(), 2);
}

#[test]
fn nothing_to_show_gives_no_caret() {
    assert!(carets_at("#let x = 1", 5).is_empty());
    assert!(carets_at("Hello", 99).is_empty());
}

const MATH: &str = "$ sum_(sigma in I_(\"internal\")) times.big.o_(\"boxes\" T) T_sigma $";

fn at(text: &str) -> usize {
    MATH.find(text).unwrap()
}

#[test]
fn a_big_operator_written_as_a_name_has_carets_on_both_sides() {
    let before = one(MATH, at("times.big.o"));
    let after = one(MATH, at("_(\"boxes\""));
    let sum_end = one(MATH, at("_(sigma"));
    assert!(before.exact && after.exact);
    assert!(
        before.x > sum_end.x && after.x > before.x,
        "{sum_end:?} {before:?} {after:?}"
    );
    // Big operators get carets as tall as their glyphs.
    assert!(before.height > one(MATH, at("sigma $") + 1).height);
}

#[test]
fn attachment_syntax_joins_the_cursor_to_what_it_opens_or_closes() {
    // After `I_`, before `("`: at the start of the subscript's text.
    let opened = one(MATH, at("(\"internal"));
    let first_letter = one(MATH, at("internal"));
    assert!(
        (opened.x - first_letter.x).abs() < 0.01,
        "{opened:?} {first_letter:?}"
    );
    // After `"internal"` and one `)`: still at the end of the subscript's text.
    let closed = one(MATH, at("\")) times") + 2);
    let last_letter = one(MATH, at("\")) times"));
    assert!(
        (closed.x - last_letter.x).abs() < 0.01,
        "{closed:?} {last_letter:?}"
    );
}

#[test]
fn strings_in_math_have_carets_between_their_letters() {
    let xs: Vec<f64> = (0..=8).map(|i| one(MATH, at("internal") + i).x).collect();
    assert!(xs.windows(2).all(|pair| pair[0] < pair[1]), "{xs:?}");
}

#[test]
fn the_edges_of_an_equation_stand_at_its_first_and_last_glyphs() {
    let before = one(MATH, 0);
    assert!(before.exact);
    assert!((before.x - one(MATH, at("sum")).x).abs() < 0.01);
    let after = one(MATH, MATH.len());
    assert!((after.x - one(MATH, at("sigma $") + 5).x).abs() < 0.01);
}

#[test]
fn a_space_typed_at_the_end_of_a_paragraph_moves_the_caret() {
    let word = one("Hello world", 11);
    let space = one("Hello world ", 12);
    let two = one("Hello world  ", 13);
    assert!(space.exact);
    assert!(
        space.x > word.x + 1.0 && space.x < word.x + 5.0,
        "{word:?} {space:?}"
    );
    assert!((two.x - space.x).abs() < 0.01); // spaces collapse into one
    // A space between words already shows: the caret is at the next word.
    let between = one("Hello world", 6);
    assert!((between.x - one("Hello world", 6).x).abs() < 0.01);
    assert!(between.x > one("Hello world", 5).x);
}

#[test]
fn kept_indexes_find_the_same_carets_on_later_pages() {
    use peertype_typst::caret::carets_with;
    use peertype_typst::glyphs::Indexes;
    let main = "#set page(height: 4cm)\nFirst\n#pagebreak()\nSecond $x$\n#pagebreak()\nThird";
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    let compiled = compile(&mut project).expect("the main file exists");
    let document = compiled.document.expect("compiling succeeds");
    let source = &compiled.sources["main.typ"];
    let indexes = Indexes::default();
    for part in ["First", "Second", "x$", "Third", "#pagebreak"] {
        let at = main.find(part).unwrap() + 1;
        let kept = carets_with(&document, source, at, Some(&indexes));
        assert_eq!(kept, carets(&document, source, at), "at {part}");
    }
    let third = carets_with(
        &document,
        source,
        main.find("Third").unwrap(),
        Some(&indexes),
    );
    assert_eq!(third[0].page, 2);
    // Text the pages do not show has no pages.
    let none = indexes
        .pages(&document)
        .of([typst::syntax::Span::detached()]);
    assert!(none.is_empty());
}

#[test]
fn after_a_break_with_nothing_yet_the_caret_starts_the_next_line() {
    let text = "Hello there";
    let start = one(text, 0);
    let end = one(text, text.len());
    // Enter at the end of the paragraph: a new paragraph's line, at the text's left edge.
    let paragraph = format!("{text}\n\n");
    let new = one(&paragraph, paragraph.len());
    assert!((new.x - start.x).abs() < 0.5, "{new:?} {start:?}");
    assert!(new.top > end.top + end.height, "{new:?} {end:?}");
    // Enter before the file's last newline: the cursor is inside the blank lines.
    let inside = format!("{text}\n\n\n");
    assert_eq!(one(&inside, text.len() + 2), new);
    assert!(
        !one(&inside, text.len() + 1).top.gt(&end.top),
        "one newline is a space"
    );
    // A line break goes down a line, less far than a paragraph.
    let line = format!("{text} \\\n");
    let broken = one(&line, line.len());
    assert!((broken.x - start.x).abs() < 0.5);
    assert!(
        broken.top > end.top && broken.top < new.top,
        "{broken:?} {new:?}"
    );
    // Where the next paragraph's text already is, the caret is there, exactly.
    let next = format!("{text}\n\nWorld");
    let at = one(&next, text.len() + 2);
    assert!(at.exact);
    assert!((at.top - new.top).abs() < at.height, "{at:?} {new:?}");
}
