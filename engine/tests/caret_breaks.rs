//! Carets where nothing shows yet: after spaces just typed (CU-04), after Enter (PG-12) and
//! Shift+Enter (PG-13), and in code (CU-03).

mod common;

use common::{compile_main, same_place};
use peertype_typst::caret::Caret;

fn caret(text: &str, cursor: usize) -> Caret {
    compile_main(text).one("main.typ", cursor)
}

/// Texts ending in spaces typed after something shown: the caret stands a space further on.
const MOVED: &[&str] = &[
    "Hello world ",
    "Hello world   ",
    "= Title ",
    "Some *bold* ",
    "- item ",
    "+ item ",
    "Inline $x$ ",
    "#set text(size: 14pt)\nBig text ",
];

#[test]
fn spaces_typed_after_text_move_the_caret_a_space_on() {
    for text in MOVED {
        let doc = compile_main(text);
        let word = doc.one("main.typ", text.trim_end().len());
        let space = doc.one("main.typ", text.len());
        assert!(space.exact, "{text:?}: {space:?}");
        let gap = space.x - word.x;
        let em = word.height / 1.1;
        assert!(
            gap > 0.15 * em && gap < 0.4 * em,
            "{text:?}: {word:?} {space:?}"
        );
        assert_eq!(space.top, word.top, "{text:?}");
    }
}

/// (text, cursor after spaces, cursor before them): spaces that do not move the caret.
const NOT_MOVED: &[(&str, &str)] = &[
    // Spaces in code draw nothing.
    ("Hello #set text(size: 12pt)", "size: "),
    ("Hi #let x = 1", "#let "),
    ("Hi #box(width: 1cm)[x]", "box(width: "),
    // After code that draws nothing there is no text to stand a space after.
    ("Hello #h(1em) ", "#h(1em) "),
];

#[test]
fn spaces_in_code_or_after_it_do_not_move_the_caret() {
    for (text, after) in NOT_MOVED {
        let doc = compile_main(text);
        let cursor = text.find(after).unwrap() + after.len();
        let spaced = doc.one("main.typ", cursor);
        let unspaced = doc.one("main.typ", cursor - 1);
        assert!(!spaced.exact, "{text:?}: {spaced:?}");
        assert!(
            same_place(&spaced, &unspaced),
            "{text:?}: {spaced:?} {unspaced:?}"
        );
    }
}

/// Text starting after a marker, with nothing shown before it: exact at its first letter.
#[test]
fn text_after_a_marker_at_the_start_has_an_exact_caret() {
    for text in [
        "= Title",
        "#set text(red)\n= Title",
        "- Title",
        "#let a = 1\n+ Title",
    ] {
        let doc = compile_main(text);
        let start = text.find("Title").unwrap();
        let caret = doc.one("main.typ", start);
        assert!(caret.exact, "{text:?}: {caret:?}");
        let marker = doc.one("main.typ", start - 2);
        assert!(
            !marker.exact && (marker.x - caret.x).abs() < 0.01,
            "{text:?}: {marker:?}"
        );
    }
}

/// (text with nothing shown at its end yet, the same with text there): the caret at the end of
/// the first stands where the second's text starts.
const BREAKS: &[(&str, &str)] = &[
    ("Hello there\n\n", "Hello there\n\nx"),
    ("Hello there \\\n", "Hello there \\\nx"),
    ("Hello there\\\n  ", "Hello there\\\n  x"),
    ("- first\n- ", "- first\n- x"),
    ("- first\n-", "- first\n- x"),
    ("+ one\n+ ", "+ one\n+ x"),
    ("+ one\n+ two\n+ ", "+ one\n+ two\n+ x"),
    ("Text\n- one\n- ", "Text\n- one\n- x"),
];

#[test]
fn after_enter_or_a_line_break_the_caret_starts_the_next_line() {
    for (empty, filled) in BREAKS {
        let new = caret(empty, empty.len());
        let text = caret(filled, filled.len() - 1);
        assert!((new.x - text.x).abs() < 1.0, "{empty:?}: {new:?} {text:?}");
        assert!(
            (new.top - text.top).abs() < new.height * 0.3,
            "{empty:?}: {new:?} {text:?}"
        );
        let before = caret(
            empty,
            empty.trim_end_matches([' ', '\n', '\\', '-', '+']).len(),
        );
        assert!(
            new.top > before.top + before.height * 0.9,
            "{empty:?}: {new:?} {before:?}"
        );
    }
}

#[test]
fn a_list_item_after_a_paragraph_break_has_its_text_caret() {
    let text = "Para\n\n- first";
    let marker = caret(text, text.find('-').unwrap());
    let first = caret(text, text.find("first").unwrap());
    assert!(!marker.exact);
    assert!(same_place(&marker, &first), "{marker:?} {first:?}");
    // With nothing in the item yet, the caret goes below the paragraph.
    let empty = "Para\n\n- ";
    let new = caret(empty, empty.len());
    assert!(new.top > caret(empty, 4).top + new.height, "{new:?}");
}

/// Enter at the end of a paragraph that a list or heading follows: blank lines stay between the
/// cursor and what follows, so the caret goes to the new line below the paragraph (PG-12).
#[test]
fn enter_before_a_list_or_heading_starts_the_next_line() {
    for next in ["- first", "+ first", "= Head"] {
        let text = format!("One two.\n\n\n\n{next}");
        let cursor = "One two.\n\n".len();
        let new = caret(&text, cursor);
        let end = caret(&text, "One two.".len());
        assert!(
            new.top > end.top + end.height * 0.9,
            "{next}: {new:?} {end:?}"
        );
        let start = caret(&text, 0);
        assert!(
            (new.x - start.x).abs() < 1.0,
            "{next}: at the line's start {new:?}"
        );
    }
}
