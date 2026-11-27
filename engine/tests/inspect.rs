//! What a cursor is in, for the preview's cards.

use std::ffi::CStr;

use peertype_typst::calls::{calls_at, set_rules, spacers};
use peertype_typst::ffi::{pt_inspect, pt_inspect_set_rules, pt_string_free};
use peertype_typst::inspect::inspect;
use peertype_typst::params::params;
use typst::syntax::Source;

fn part<'a>(text: &'a str, range: &std::ops::Range<usize>) -> &'a str {
    &text[range.clone()]
}

#[test]
fn the_calls_around_a_cursor_innermost_first_with_their_arguments() {
    let text = "A #block(width: 50%, fill: red)[in #text(blue)[here]] b";
    let source = Source::detached(text);
    let calls = calls_at(&source, text.find("here").unwrap());
    let names: Vec<_> = calls.iter().map(|c| c.name.as_str()).collect();
    assert_eq!(names, ["text", "block"]);
    let block = &calls[1];
    assert_eq!(
        part(text, &block.range),
        "#block(width: 50%, fill: red)[in #text(blue)[here]]"
    );
    assert_eq!(
        part(text, block.parens.as_ref().unwrap()),
        "(width: 50%, fill: red)"
    );
    assert_eq!(block.items.len(), 3);
    assert_eq!(block.items[0].name.as_deref(), Some("width"));
    assert_eq!(part(text, &block.items[0].value), "50%");
    assert_eq!(block.items[2].name, None);
    assert_eq!(block.items[2].kind, "content block");
    assert_eq!(block.items[2].call, None);
    assert!(calls_at(&source, text.len() - 1).is_empty());
    assert!(calls_at(&source, 0).is_empty());
}

#[test]
fn nested_calls_in_arguments_and_set_rules() {
    let text = "#table(columns: 2, table.header([A], [B]), table.cell(colspan: 2)[x])";
    let source = Source::detached(text);
    let table = &calls_at(&source, text.find("columns").unwrap())[0];
    assert_eq!(table.name, "table");
    let header = table.items[1].call.as_ref().expect("a call");
    assert_eq!(header.name, "table.header");
    assert_eq!(header.items.len(), 2);
    let cell = table.items[2].call.as_ref().expect("a call");
    assert_eq!(cell.items[0].name.as_deref(), Some("colspan"));

    let text = "#set text(size: 11pt)\n#set heading(numbering: \"1.\")\nHi";
    let rules = set_rules(&Source::detached(text));
    assert_eq!(rules.len(), 2);
    assert!(rules[0].set);
    assert_eq!(rules[0].name, "text");
    assert_eq!(part(text, &rules[1].callee), "heading");
    assert_eq!(part(text, &rules[0].range), "#set text(size: 11pt)");
}

#[test]
fn spacers_are_the_calls_that_draw_nothing() {
    let text = "A\n#v(1em)\nB #h(2cm) C\n#pagebreak()\n#let x = v(1em)\n#block(v(1em))";
    let found = spacers(&Source::detached(text));
    let names: Vec<_> = found.iter().map(|c| c.name.as_str()).collect();
    assert_eq!(names, ["v", "h", "pagebreak"]);
    assert_eq!(part(text, &found[0].range), "#v(1em)");
}

#[test]
fn parameters_come_from_typst() {
    let block = params("block").expect("block is Typst's");
    let width = block.iter().find(|p| p.name == "width").unwrap();
    assert!(width.types.contains(&"auto".to_string()));
    assert!(width.types.contains(&"relative".to_string()));
    assert!(width.settable && width.named);
    let image = params("image").unwrap();
    let fit = image.iter().find(|p| p.name == "fit").unwrap();
    assert!(fit.options.contains(&"\"cover\"".to_string()));
    assert_eq!(fit.default.as_deref(), Some("\"cover\""));
    let cell = params("table.cell").unwrap();
    assert!(cell.iter().any(|p| p.name == "colspan"));
    assert!(params("nonsense").is_none());
    assert!(params("text").unwrap().iter().any(|p| p.name == "fill"));
}

#[test]
fn references_and_citations() {
    let text = "See @intro[Chapter] and #cite(<knuth>, supplement: [p. 7]) or @x.";
    let source = Source::detached(text);
    let at = inspect(&source, text.find("intro").unwrap() + 1)
        .reference
        .unwrap();
    assert_eq!(at.name, "intro");
    assert_eq!(at.form, "at");
    assert_eq!(part(text, &at.supplement.unwrap()), "Chapter");
    let cite = inspect(&source, text.find("knuth").unwrap())
        .reference
        .unwrap();
    assert_eq!(cite.form, "cite");
    assert_eq!(cite.name, "knuth");
    assert_eq!(part(text, &cite.supplement.unwrap()), "[p. 7]");
    let bare = inspect(&source, text.rfind('x').unwrap())
        .reference
        .unwrap();
    assert_eq!(bare.name, "x");
    assert!(inspect(&source, 1).reference.is_none());
}

#[test]
fn headings_figures_and_equations_with_their_labels() {
    let text = "= Intro <intro>\n== Plain\n#figure(image(\"a.png\"), caption: [Cap]) <fig>\n$ x $";
    let source = Source::detached(text);
    let heading = inspect(&source, 3).labelled.unwrap();
    assert_eq!(heading.kind, "heading");
    assert_eq!(heading.label.as_ref().unwrap().1, "intro");
    let plain = inspect(&source, text.find("Plain").unwrap() + 1)
        .labelled
        .unwrap();
    assert!(plain.label.is_none());
    assert_eq!(plain.insert, text.find("Plain").unwrap() + 5);
    let figure = inspect(&source, text.find("Cap").unwrap())
        .labelled
        .unwrap();
    assert_eq!(figure.kind, "figure");
    assert_eq!(part(text, &figure.label.unwrap().0), "<fig>");
    let equation = inspect(&source, text.rfind('x').unwrap()).labelled.unwrap();
    assert_eq!(equation.kind, "equation");
    assert!(equation.label.is_none());
    assert_eq!(equation.insert, text.len());
}

#[test]
fn code_that_makes_the_text() {
    let text =
        "#let name = \"Ada\"\n#for i in range(2) [Item]\n#show heading: set text(red)\nPlain";
    let source = Source::detached(text);
    let made = inspect(&source, text.find("Ada").unwrap())
        .generated
        .unwrap();
    assert_eq!((made.kind, made.name.as_deref()), ("let", Some("name")));
    assert_eq!(
        inspect(&source, text.find("Item").unwrap())
            .generated
            .unwrap()
            .kind,
        "for"
    );
    let show = inspect(&source, text.find("red").unwrap())
        .generated
        .unwrap();
    assert_eq!((show.kind, show.name.as_deref()), ("show", Some("heading")));
    assert!(
        inspect(&source, text.find("Plain").unwrap() + 1)
            .generated
            .is_none()
    );
}

fn json_of(text: *mut std::ffi::c_char) -> serde_json::Value {
    assert!(!text.is_null());
    // SAFETY: a string from pt_inspect, freed right after.
    let parsed = serde_json::from_str(unsafe { CStr::from_ptr(text) }.to_str().unwrap()).unwrap();
    // SAFETY: as above.
    unsafe { pt_string_free(text) };
    parsed
}

#[test]
fn the_c_interface_gives_json_in_utf16_positions() {
    let text = "ü #v(1em) é";
    // SAFETY: a valid buffer.
    let found = json_of(unsafe { pt_inspect(text.as_ptr().cast(), text.len(), 5) });
    let call = &found["calls"][0];
    assert_eq!(call["name"], "v");
    assert_eq!(call["range"]["start"], 2); // UTF-16: ü is one unit
    assert_eq!(call["range"]["end"], 9);
    assert_eq!(call["items"][0]["value"]["start"], 5);
    assert!(
        call["params"]
            .as_array()
            .unwrap()
            .iter()
            .any(|p| p["name"] == "amount")
    );
    assert_eq!(found["mode"], "code");
    // A second text reuses the parse where it is the same.
    let rules = "#set text(size: 9pt)";
    // SAFETY: a valid buffer.
    let found = json_of(unsafe { pt_inspect_set_rules(rules.as_ptr().cast(), rules.len()) });
    assert_eq!(found[0]["name"], "text");
    // SAFETY: a position past the end gives NULL.
    assert!(unsafe { pt_inspect(text.as_ptr().cast(), text.len(), 99) }.is_null());
}
