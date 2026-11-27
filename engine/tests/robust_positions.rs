//! No place makes the engine panic: every byte, inside multi-byte characters and past the end
//! too, of finished texts and of texts in the middle of being typed.

mod common;

use common::{CHAPTER, RICH, boundaries, compile_main, rich};
use peertype_typst::calls::calls_at;
use peertype_typst::equation::equation_at;
use peertype_typst::format::{Command, apply, styles_at};
use peertype_typst::inspect::inspect;
use peertype_typst::link::link_at;
use typst::syntax::Source;

/// Texts cut off while being typed: unclosed markup, code, math and strings.
const UNFINISHED: &[&str] = &[
    "",
    "😀",
    "ü",
    "$a + ",
    "$ mat(1, 2; ",
    "#link(\"https://",
    "#link(<",
    "*bold _both",
    "= ",
    "- ",
    "+ ü\n+ ",
    "/ Term",
    "#table(columns: 2, [a],",
    "`raw",
    "```rust\nfn",
    "@",
    "<lab",
    "#let f(x) = ",
    "#set text(",
    "#{ let a = (",
    "a \\",
    "// comment ü",
    "/* block",
];

#[test]
fn parsing_at_every_byte_of_every_text_never_panics() {
    for text in UNFINISHED.iter().chain([&RICH, &CHAPTER]) {
        let source = Source::detached(*text);
        for byte in 0..=text.len() + 2 {
            let _ = equation_at(&source, byte);
            let _ = link_at(&source, byte);
            let _ = calls_at(&source, byte);
            let _ = inspect(&source, byte);
            let _ = styles_at(text, byte);
        }
    }
}

#[test]
fn formatting_at_every_place_of_unfinished_texts_never_panics() {
    let commands = [
        Command::Bold,
        Command::Code,
        Command::Math,
        Command::DisplayMath,
        Command::Link,
        Command::Heading(2),
        Command::Bullet,
        Command::Quote,
    ];
    for text in UNFINISHED {
        let places = boundaries(text);
        for command in commands {
            for &from in &places {
                for &to in places.iter().filter(|&&to| to >= from) {
                    let _ = apply(text, from..to, command);
                }
            }
        }
    }
}

#[test]
fn carets_and_selections_at_every_byte_never_panic() {
    let doc = rich();
    for (path, text) in [("main.typ", RICH), ("chapter.typ", CHAPTER)] {
        for byte in 0..=text.len() + 2 {
            let _ = doc.carets(path, byte);
            let _ = doc.selection(path, byte..byte + 5);
            let _ = doc.selection(path, byte.saturating_sub(40)..byte);
        }
    }
    for text in ["😀", "ü", "$ü$", "- ", "+ ü\n+ ", "a \\\n", "= "] {
        let doc = compile_main(text);
        for byte in 0..=text.len() + 2 {
            let _ = doc.carets("main.typ", byte);
            let _ = doc.selection("main.typ", 0..byte);
        }
    }
}

#[test]
fn clicks_anywhere_on_and_off_the_pages_never_panic() {
    let doc = rich();
    for page in 0..=doc.document.pages().len() {
        for step in -2..40 {
            let at = f64::from(step) * 10.0;
            let _ = doc.hit(page, at, at);
            let _ = doc.hit(page, at * 2.0, 5.0);
        }
        let _ = doc.hit(page, f64::NAN, 0.0);
        let _ = doc.hit(page, f64::INFINITY, f64::NEG_INFINITY);
    }
}
