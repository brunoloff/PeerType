//! The toolbar's styles at every kind of place (FM-06, FM-07), and its commands at every place
//! (FM-02 to FM-11): edits always in the text, on character boundaries.

mod common;

use common::{at, boundaries};
use peertype_typst::format::{Command, Mode, Styles, apply, styles_at};

const TEXT: &str = "= Head *bold* <h>
Plain *bold _both_* #underline[under] #strike[gone] #highlight[lit] `code` H#sub[2]O x#super[2] end
#link(\"https://a.b\")[site] #footnote[note] #quote[said] $x$ and #h(1em) more ü😀
$ y $
- bullet *b*
+ numbered
/ Term: desc
#let v = 1
";

/// Styles with these set, in markup.
fn with(set: impl FnOnce(&mut Styles)) -> Styles {
    let mut styles = Styles::default();
    set(&mut styles);
    styles
}

/// (place, offset after it, the styles there) in paragraphs and headings.
fn inline_cases() -> Vec<(&'static str, usize, Styles)> {
    vec![
        ("Head", 1, with(|s| s.heading = 1)),
        ("*bold* <h>", 3, with(|s| (s.heading, s.bold) = (1, true))),
        // A heading's label follows its text rather than being in it.
        ("<h>", 1, Styles::default()),
        ("Plain", 0, Styles::default()),
        ("bold _", 2, with(|s| s.bold = true)),
        ("both", 2, with(|s| (s.bold, s.italic) = (true, true))),
        ("_both_", 0, with(|s| s.bold = true)),
        ("under]", 2, with(|s| s.underline = true)),
        (
            "#underline",
            3,
            with(|s| (s.mode, s.underline) = (Mode::Code, true)),
        ),
        // Just after a call, raw text or an equation, typing goes on in markup.
        ("under] ", 6, Styles::default()),
        ("gone", 1, with(|s| s.strike = true)),
        ("lit", 1, with(|s| s.highlight = true)),
        ("code`", 2, with(|s| (s.mode, s.code) = (Mode::Raw, true))),
        ("code` ", 5, Styles::default()),
        ("2]O", 0, with(|s| s.subscript = true)),
        ("2] end", 1, with(|s| s.superscript = true)),
        ("site", 1, with(|s| s.link = true)),
        ("note]", 1, with(|s| s.footnote = true)),
        ("said", 1, with(|s| s.quote = true)),
        ("x$ and", 0, with(|s| (s.mode, s.math) = (Mode::Math, true))),
        ("x$ and", 2, Styles::default()),
        ("1em", 1, with(|s| s.mode = Mode::Code)),
        ("1em) more", 4, Styles::default()),
        ("😀", 4, Styles::default()),
    ]
}

/// (place, offset after it, the styles there) in display math, lists and code.
fn block_cases() -> Vec<(&'static str, usize, Styles)> {
    vec![
        (
            "y $",
            0,
            with(|s| (s.mode, s.display_math) = (Mode::Math, true)),
        ),
        ("bullet", 1, with(|s| s.list = 1)),
        ("b*\n", 1, with(|s| (s.list, s.bold) = (1, true))),
        ("numbered", 1, with(|s| s.list = 2)),
        ("Term", 1, with(|s| s.list = 3)),
        ("desc", 1, with(|s| s.list = 3)),
        ("v = 1", 0, with(|s| s.mode = Mode::Code)),
    ]
}

#[test]
fn the_styles_at_each_kind_of_place() {
    for (place, offset, expected) in inline_cases().into_iter().chain(block_cases()) {
        let cursor = at(TEXT, place) + offset;
        assert_eq!(styles_at(TEXT, cursor), expected, "at {place:?}+{offset}");
    }
    assert_eq!(styles_at(TEXT, 0).mode, Mode::Markup);
    assert_eq!(styles_at(TEXT, TEXT.len()), Styles::default());
    assert_eq!(styles_at("", 0), Styles::default());
}

const COMMANDS: &[Command] = &[
    Command::Bold,
    Command::Italic,
    Command::Underline,
    Command::Strike,
    Command::Highlight,
    Command::Code,
    Command::Superscript,
    Command::Subscript,
    Command::Math,
    Command::DisplayMath,
    Command::Link,
    Command::Footnote,
    Command::Paragraph,
    Command::Heading(1),
    Command::Heading(3),
    Command::Bullet,
    Command::Numbered,
    Command::Quote,
];

/// An edit of `text` stays inside it, on character boundaries, and selects inside the result.
fn check_edit(text: &str, from: usize, to: usize, command: Command) {
    let Some(edit) = apply(text, from..to, command) else {
        return;
    };
    let what = format!("{command:?} on {from}..{to}");
    assert!(
        edit.range.start <= edit.range.end && edit.range.end <= text.len(),
        "{what}"
    );
    assert!(text.is_char_boundary(edit.range.start) && text.is_char_boundary(edit.range.end));
    let mut after = text.to_string();
    after.replace_range(edit.range.clone(), &edit.text);
    let selection = edit.selection.clone();
    assert!(
        selection.start <= selection.end && selection.end <= after.len(),
        "{what}"
    );
    assert!(
        after.is_char_boundary(selection.start),
        "{what}: {selection:?}"
    );
    assert!(
        after.is_char_boundary(selection.end),
        "{what}: {selection:?}"
    );
}

#[test]
fn every_command_at_every_place_gives_a_well_formed_edit_or_none() {
    let places = boundaries(TEXT);
    for command in COMMANDS {
        for (i, &from) in places.iter().enumerate() {
            check_edit(TEXT, from, from, *command);
            let to = places[(i + 3).min(places.len() - 1)];
            check_edit(TEXT, from, to, *command);
        }
    }
}

#[test]
fn styles_after_embedded_code_can_be_switched_on() {
    // Right after a call's bracket, an equation's dollar or raw text's backtick.
    for (text, cursor) in [("#underline[a] b", 13), ("$x$ b", 3), ("`c` b", 3)] {
        let edit = apply(text, cursor..cursor + 2, Command::Bold).expect("in markup");
        let mut after = text.to_string();
        after.replace_range(edit.range, &edit.text);
        assert!(after.ends_with("*b*"), "{text:?} became {after:?}");
    }
}
