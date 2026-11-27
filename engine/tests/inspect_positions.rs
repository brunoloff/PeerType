//! What the preview's cards see at every place (WG-01 to WG-10): calls, references, labelled
//! elements and generating code, in bytes and through pt_inspect's UTF-16 JSON.

mod common;

use std::ffi::CStr;

use common::{at, boundaries};
use peertype_typst::calls::{calls_at, set_rules, spacers};
use peertype_typst::ffi::{pt_inspect, pt_string_free};
use peertype_typst::inspect::inspect;
use serde_json::Value;
use typst::syntax::Source;

const TEXT: &str = "#set text(size: 11pt)\n#set heading(numbering: \"1.\")\n= Intro <intro>\nSee @intro[Sec.] and #ref(<fig>) or @knuth, #cite(<knuth>, supplement: [p. 2]). ü😀\n#figure(rect(width: 2cm)[Box], caption: [Cap]) <fig>\n$ x^2 $ <eq>\n#table(columns: (1fr, 2cm), table.header([*A*], [B]), table.cell(colspan: 2)[wide])\n#let name = \"Ada\"\n#for i in range(2) [Item #i]\n#show heading: set text(red)\n#context counter(page).display()\nA #v(1em) B #h(2cm) C\n#pagebreak()\n#block(fill: red)[#text(blue)[deep]]\n";

#[test]
fn calls_around_every_place_contain_it_innermost_first() {
    let source = Source::detached(TEXT);
    for cursor in boundaries(TEXT) {
        let calls = calls_at(&source, cursor);
        for call in &calls {
            let range = &call.range;
            assert!(
                range.start < cursor && cursor < range.end,
                "@{cursor}: {call:?}"
            );
            assert!(range.start <= call.callee.start && call.callee.end <= call.args.end);
            assert_eq!(&TEXT[call.callee.clone()], call.name, "@{cursor}");
        }
        for pair in calls.windows(2) {
            let (inner, outer) = (&pair[0].range, &pair[1].range);
            assert!(
                outer.start <= inner.start && inner.end <= outer.end,
                "@{cursor}"
            );
        }
    }
}

/// (place, offset, the calls there by name, innermost first).
const CALLS: &[(&str, usize, &[&str])] = &[
    ("size: 11pt", 2, &["text"]),
    ("numbering", 1, &["heading"]),
    ("width: 2cm", 1, &["rect", "figure"]),
    ("Box", 1, &["rect", "figure"]),
    ("Cap", 1, &["figure"]),
    ("*A*", 1, &["table.header", "table"]),
    ("colspan", 1, &["table.cell", "table"]),
    ("wide", 1, &["table.cell", "table"]),
    ("columns", 1, &["table"]),
    ("deep", 1, &["text", "block"]),
    ("1em", 1, &["v"]),
    ("Intro", 1, &[]),
    ("Item", 1, &[]),
];

#[test]
fn the_calls_at_each_kind_of_place() {
    let source = Source::detached(TEXT);
    for (place, offset, names) in CALLS {
        let found: Vec<String> = calls_at(&source, at(TEXT, place) + offset)
            .into_iter()
            .map(|c| c.name)
            .collect();
        assert_eq!(found, *names, "at {place:?}");
    }
}

#[test]
fn references_labels_and_generating_code_at_each_kind_of_place() {
    let source = Source::detached(TEXT);
    let found = |place: &str, offset: usize| inspect(&source, at(TEXT, place) + offset);
    let reference = |place, offset| found(place, offset).reference.map(|r| (r.name, r.form));
    assert_eq!(reference("@intro", 2), Some(("intro".into(), "at")));
    assert_eq!(reference("Sec.]", 1), Some(("intro".into(), "at")));
    assert_eq!(reference("<fig>)", 1), Some(("fig".into(), "ref")));
    assert_eq!(reference("@knuth", 3), Some(("knuth".into(), "at")));
    assert_eq!(reference("p. 2", 1), Some(("knuth".into(), "cite")));
    assert_eq!(reference("See", 1), None);
    let labelled = |place, offset| found(place, offset).labelled.map(|l| (l.kind, l.label));
    let intro = labelled("Intro", 2).expect("a heading");
    assert_eq!(
        (intro.0, intro.1.map(|l| l.1)),
        ("heading", Some("intro".into()))
    );
    assert_eq!(labelled("Box", 1).map(|l| l.0), Some("figure"));
    assert_eq!(labelled("x^2", 1).map(|l| l.0), Some("equation"));
    assert_eq!(labelled("A #v", 0), None);
    let generated = |place, offset| found(place, offset).generated.map(|g| (g.kind, g.name));
    assert_eq!(generated("Ada", 1), Some(("let", Some("name".into()))));
    assert_eq!(generated("Item", 1).map(|g| g.0), Some("for"));
    assert_eq!(
        generated("red)\n#context", 1).map(|g| g.1),
        Some(Some("heading".into()))
    );
    assert_eq!(generated("counter", 1).map(|g| g.0), Some("context"));
    assert_eq!(generated("A #v", 0), None);
}

#[test]
fn spacers_and_set_rules_of_the_whole_text() {
    let source = Source::detached(TEXT);
    let names: Vec<String> = spacers(&source).into_iter().map(|c| c.name).collect();
    assert_eq!(names, ["v", "h", "pagebreak"]);
    let rules: Vec<String> = set_rules(&source).into_iter().map(|c| c.name).collect();
    assert_eq!(
        rules,
        ["text", "heading", "text"],
        "the show rule's set too"
    );
}

fn inspect_json(position: usize) -> Option<Value> {
    // SAFETY: a valid buffer; the string is freed right after.
    let raw = unsafe { pt_inspect(TEXT.as_ptr().cast(), TEXT.len(), position) };
    if raw.is_null() {
        return None;
    }
    // SAFETY: a NUL-terminated string from pt_inspect.
    let text = unsafe { CStr::from_ptr(raw) }.to_str().unwrap().to_string();
    // SAFETY: as above, not used afterwards.
    unsafe { pt_string_free(raw) };
    Some(serde_json::from_str(&text).unwrap())
}

/// Every {"start", "end"} range in a JSON value lies in the text, the right way round.
fn check_ranges(value: &Value, length: u64, at: usize) {
    match value {
        Value::Object(map) => {
            if let (Some(start), Some(end)) = (map.get("start"), map.get("end")) {
                let (start, end) = (start.as_u64().unwrap(), end.as_u64().unwrap());
                assert!(start <= end && end <= length, "@{at}: {value}");
            }
            map.values().for_each(|v| check_ranges(v, length, at));
        }
        Value::Array(items) => items.iter().for_each(|v| check_ranges(v, length, at)),
        _ => {}
    }
}

#[test]
fn the_c_interface_inspects_every_utf16_position() {
    let length = TEXT.encode_utf16().count();
    let source = Source::detached(TEXT);
    for position in 0..=length {
        let found = inspect_json(position).unwrap_or_else(|| panic!("NULL at {position}"));
        check_ranges(&found, length as u64, position);
        let byte = source.lines().utf16_to_byte(position).unwrap();
        let calls = calls_at(&source, byte);
        let names: Vec<&str> = calls.iter().map(|c| c.name.as_str()).collect();
        let json_names: Vec<&str> = found["calls"]
            .as_array()
            .unwrap()
            .iter()
            .map(|c| c["name"].as_str().unwrap())
            .collect();
        assert_eq!(json_names, names, "@{position}");
    }
    assert!(inspect_json(length + 1).is_none());
}
