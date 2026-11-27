//! The equation around a cursor.

use peertype_typst::equation::equation_at;
use typst::syntax::Source;

#[test]
fn finds_the_innermost_equation_between_its_dollars() {
    let text = "Inline $a + b$ and\n$ sum_k x_k $\ndone";
    let source = Source::detached(text);
    let inline = equation_at(&source, text.find('+').unwrap()).unwrap();
    assert_eq!(&text[inline.range.clone()], "$a + b$");
    assert!(!inline.block);
    let display = equation_at(&source, text.find("x_k").unwrap()).unwrap();
    assert_eq!(&text[display.range], "$ sum_k x_k $");
    assert!(display.block);
}

#[test]
fn the_dollars_themselves_and_text_are_outside() {
    let text = "Inline $a$ text";
    let source = Source::detached(text);
    assert!(equation_at(&source, text.find('$').unwrap()).is_none()); // before the opening $
    assert!(equation_at(&source, text.rfind('$').unwrap() + 1).is_none()); // after the closing
    assert!(equation_at(&source, 2).is_none());
}
