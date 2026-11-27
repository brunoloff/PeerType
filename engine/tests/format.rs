//! The toolbar's formatting: styles at a place, and the edits that switch them.

use peertype_typst::format::{Command, Edit, Mode, apply, styles_at};

/// The text after applying a command to the selection (given as "[" and "]" in `marked`, or
/// "|" for a cursor), with the new selection marked the same way.
fn run(marked: &str, command: Command) -> String {
    let (text, selection) = unmark(marked);
    let Edit {
        range,
        text: new,
        selection: chosen,
    } = apply(&text, selection, command).expect("applies");
    let mut out = text.clone();
    out.replace_range(range, &new);
    mark(&out, chosen)
}

fn unmark(marked: &str) -> (String, std::ops::Range<usize>) {
    if let Some(at) = marked.find('|') {
        return (marked.replacen('|', "", 1), at..at);
    }
    let start = marked.find('[').unwrap();
    let end = marked.find(']').unwrap() - 1;
    (marked.replacen('[', "", 1).replacen(']', "", 1), start..end)
}

fn mark(text: &str, selection: std::ops::Range<usize>) -> String {
    if selection.is_empty() {
        return format!("{}|{}", &text[..selection.start], &text[selection.start..]);
    }
    format!(
        "{}[{}]{}",
        &text[..selection.start],
        &text[selection.clone()],
        &text[selection.end..]
    )
}

#[test]
fn bold_wraps_the_selection_and_comes_off_again() {
    assert_eq!(run("a [word] b", Command::Bold), "a *[word]* b");
    assert_eq!(run("a *[word]* b", Command::Bold), "a [word] b");
    // Spaces at the selection's ends stay outside.
    assert_eq!(run("a[ word ]b", Command::Bold), "a *[word]* b");
}

#[test]
fn with_no_selection_the_word_at_the_cursor_is_styled() {
    assert_eq!(run("one tw|o three", Command::Italic), "one _[two]_ three");
    assert_eq!(run("one | three", Command::Bold), "one *|* three");
}

#[test]
fn inside_a_word_or_across_paragraphs_the_function_is_used() {
    assert_eq!(
        run("un[believ]able", Command::Bold),
        "un#strong[[believ]]able"
    );
    assert_eq!(run("[one\n\ntwo]", Command::Italic), "#emph[[one\n\ntwo]]");
    assert_eq!(run("#strong[wo|rd]", Command::Bold), "wo|rd");
}

#[test]
fn styles_without_markup_use_functions() {
    assert_eq!(run("a [b] c", Command::Underline), "a #underline[[b]] c");
    assert_eq!(run("a #underline[b|] c", Command::Underline), "a b| c");
    assert_eq!(run("H[2]O", Command::Subscript), "H#sub[[2]]O");
}

#[test]
fn a_link_selects_its_address_to_type() {
    assert_eq!(
        run("see [the docs]", Command::Link),
        "see #link(\"[https://]\")[the docs]"
    );
    assert_eq!(
        run("[https://typst.app]", Command::Link),
        "#link(\"https://typst.app\")|"
    );
}

#[test]
fn math_and_code_toggle() {
    assert_eq!(run("let [x] be", Command::Math), "let $[x]$ be");
    assert_eq!(run("let $x|$ be", Command::Math), "let x| be");
    assert_eq!(run("run [ls]", Command::Code), "run `[ls]`");
    assert_eq!(run("[x + y]", Command::DisplayMath), "$ [x + y] $");
    assert_eq!(run("$ x |+ y $", Command::DisplayMath), "x |+ y");
}

#[test]
fn nothing_is_styled_in_code_or_math() {
    let text = "#let x = 1";
    assert!(apply(text, 6..6, Command::Bold).is_none());
    assert_eq!(styles_at(text, 6).mode, Mode::Code);
    assert_eq!(styles_at("$a + b$", 3).mode, Mode::Math);
    // Spaces in a call's arguments are code; its content block is markup again.
    let table = "#table(\n  [a],\n  [b],\n)";
    assert_eq!(
        styles_at(table, table.find("  [b]").unwrap() + 1).mode,
        Mode::Code
    );
    assert_eq!(
        styles_at(table, table.find("[b]").unwrap() + 2).mode,
        Mode::Markup
    );
    assert_eq!(styles_at("#underline[x]", 2).mode, Mode::Code);
}

#[test]
fn headings_and_lists_apply_to_whole_lines() {
    assert_eq!(run("Intro|duction", Command::Heading(1)), "= Intro|duction");
    assert_eq!(run("= Intro|duction", Command::Heading(1)), "Intro|duction");
    assert_eq!(
        run("= Intro|duction", Command::Heading(2)),
        "== Intro|duction"
    );
    assert_eq!(run("[one\ntwo]", Command::Bullet), "- [one\n- two]");
    assert_eq!(run("- [one\n- two]", Command::Bullet), "[one\ntwo]");
    assert_eq!(run("- o|ne", Command::Numbered), "+ o|ne");
    assert_eq!(run("== Ti|tle", Command::Paragraph), "Ti|tle");
}

#[test]
fn a_quote_goes_around_lines_and_comes_off() {
    assert_eq!(
        run("Wise |words", Command::Quote),
        "#quote(block: true)[\nWise |words\n]"
    );
    assert_eq!(
        run("#quote(block: true)[\nWise |words\n]", Command::Quote),
        "Wise |words"
    );
}

#[test]
fn styles_are_reported_where_they_apply() {
    let text = "= Title\n*bold _both_* and #underline[under]\n- item $x$";
    let at = |part: &str| text.find(part).unwrap() + 1;
    assert_eq!(styles_at(text, at("Title")).heading, 1);
    let both = styles_at(text, at("both"));
    assert!(both.bold && both.italic && !both.underline);
    assert!(styles_at(text, at("under")).underline);
    assert_eq!(styles_at(text, at("item")).list, 1);
    assert!(styles_at(text, at("x$")).math);
    assert!(!styles_at(text, at("and")).bold);
}
