//! Syntax colouring (SY-01), and colouring every state of a text while it is typed (SY-02).

mod common;

use common::{RICH, at, boundaries};
use peertype_typst::highlight::{Highlight, highlights};
use typst::syntax::Tag;

const TEXT: &str = "// A comment ü\n= Heading <lbl>\n*strong* _emph_ `raw` https://typst.app @lbl \\# 😀\n- item\n#let x = 1 + 2.5\n#link(\"s\")[t] $a^2 + b$ /* block */ #nope(\n";

fn utf16(text: &str, byte: usize) -> usize {
    text[..byte].encode_utf16().count()
}

/// The tag of the highlight covering the UTF-16 unit at a byte of TEXT.
fn tag_at(found: &[Highlight], byte: usize) -> Option<Tag> {
    let unit = utf16(TEXT, byte);
    found
        .iter()
        .find(|h| h.start <= unit && unit < h.end)
        .map(|h| h.tag)
}

#[test]
fn each_kind_of_syntax_has_its_colour() {
    let found = highlights(TEXT);
    let cases = [
        ("A comment", Tag::Comment),
        ("Heading", Tag::Heading),
        ("<lbl>", Tag::Label),
        ("strong", Tag::Strong),
        ("emph", Tag::Emph),
        ("raw`", Tag::Raw),
        ("typst.app", Tag::Link),
        ("@lbl", Tag::Ref),
        ("\\#", Tag::Escape),
        ("- item", Tag::ListMarker),
        ("let", Tag::Keyword),
        ("1 +", Tag::Number),
        ("2.5", Tag::Number),
        ("link(", Tag::Function),
        ("\"s\"", Tag::String),
        ("^2", Tag::MathOperator),
        ("block */", Tag::Comment),
    ];
    for (place, tag) in cases {
        assert_eq!(tag_at(&found, at(TEXT, place)), Some(tag), "at {place:?}");
    }
    assert_eq!(tag_at(&found, at(TEXT, "item")), None, "plain text");
    assert_eq!(tag_at(&found, at(TEXT, "😀")), None, "plain text");
}

/// Highlights are in order, do not overlap, are not empty and lie inside the text.
fn check_well_formed(text: &str) {
    let found = highlights(text);
    let length = text.encode_utf16().count();
    for pair in found.windows(2) {
        assert!(pair[0].end <= pair[1].start, "{text:?}: {pair:?}");
    }
    for h in &found {
        assert!(h.start < h.end && h.end <= length, "{text:?}: {h:?}");
    }
}

#[test]
fn every_state_of_a_text_being_typed_is_coloured_in_order() {
    for text in [TEXT, RICH] {
        for end in boundaries(text) {
            check_well_formed(&text[..end]);
        }
    }
}

#[test]
fn colours_start_and_end_at_utf16_positions() {
    let found = highlights(TEXT);
    let comment = &found[0];
    assert_eq!(
        (comment.start, comment.end),
        (0, utf16(TEXT, at(TEXT, "\n=")))
    );
    let label = found.iter().find(|h| h.tag == Tag::Label).expect("a label");
    let start = at(TEXT, "<lbl>");
    assert_eq!(
        (label.start, label.end),
        (utf16(TEXT, start), utf16(TEXT, start + 5))
    );
    // An error is coloured where it is.
    let error = found
        .iter()
        .find(|h| h.tag == Tag::Error)
        .expect("an error");
    assert!(error.start >= utf16(TEXT, at(TEXT, "#nope")), "{error:?}");
}
