//! The link around every place of a text (LK-01, LK-02, LK-04, LK-05), in bytes and through the
//! C interface's JSON in UTF-16 (pt_inspect_link), and where label links go (LK-06).

mod common;

use std::ffi::CStr;
use std::ops::Range;

use common::{at, boundaries, compile_files};
use peertype_typst::ffi::{pt_inspect_link, pt_string_free};
use peertype_typst::label_place::label_place;
use peertype_typst::link::{Link, link_at};
use serde_json::{Value, json};
use typst::syntax::Source;

const TEXT: &str = "A #link(\"https://typst.app\")[the *docs*] b #link(<sec>)[go] c \
https://example.org/path?q=1 d #link(\"mailto:x@y.z\") e\n\
😀 #link(\"https://a.b\")[nested #emph[ünï]] f #link(<fig>)[] g\n\
= Sec <sec>\n";

/// Each link of TEXT: all of it, its target and its body, as written.
const LINKS: &[(&str, &str, Option<&str>)] = &[
    (
        "#link(\"https://typst.app\")[the *docs*]",
        "\"https://typst.app\"",
        Some("the *docs*"),
    ),
    ("#link(<sec>)[go]", "<sec>", Some("go")),
    (
        "https://example.org/path?q=1",
        "https://example.org/path?q=1",
        None,
    ),
    ("#link(\"mailto:x@y.z\")", "\"mailto:x@y.z\"", None),
    (
        "#link(\"https://a.b\")[nested #emph[ünï]]",
        "\"https://a.b\"",
        Some("nested #emph[ünï]"),
    ),
    ("#link(<fig>)[]", "<fig>", Some("")),
];

fn within(outer: &Range<usize>, needle: &str) -> Range<usize> {
    let start = outer.start + TEXT[outer.clone()].find(needle).unwrap();
    start..start + needle.len()
}

/// The expected links of TEXT in bytes.
fn expected() -> Vec<Link> {
    LINKS
        .iter()
        .map(|(all, target, body)| {
            let start = at(TEXT, all);
            let range = start..start + all.len();
            Link {
                target: within(&range, target),
                body: body
                    .map(|b| within(&range, &format!("[{b}]")))
                    .map(|brackets| brackets.start + 1..brackets.end - 1),
                range,
            }
        })
        .collect()
}

#[test]
fn every_place_strictly_inside_a_link_finds_it_and_others_none() {
    let source = Source::detached(TEXT);
    let links = expected();
    for cursor in boundaries(TEXT) {
        let inside = links
            .iter()
            .find(|l| l.range.start < cursor && cursor < l.range.end);
        assert_eq!(link_at(&source, cursor).as_ref(), inside, "@{cursor}");
    }
}

fn utf16(byte: usize) -> usize {
    TEXT[..byte].encode_utf16().count()
}

fn json_link(link: &Link) -> Value {
    let body = link
        .body
        .clone()
        .unwrap_or(link.target.end..link.target.end);
    json!({
        "start": utf16(link.range.start), "end": utf16(link.range.end),
        "targetStart": utf16(link.target.start), "targetEnd": utf16(link.target.end),
        "bodyStart": utf16(body.start), "bodyEnd": utf16(body.end),
        "hasBody": link.body.is_some(),
    })
}

/// pt_inspect_link at a UTF-16 position; None for a NULL result.
fn inspect_link(position: usize) -> Option<Value> {
    // SAFETY: a valid buffer; the result is freed right after.
    let raw = unsafe { pt_inspect_link(TEXT.as_ptr().cast(), TEXT.len(), position) };
    if raw.is_null() {
        return None;
    }
    // SAFETY: a NUL-terminated string from pt_inspect_link.
    let text = unsafe { CStr::from_ptr(raw) }.to_str().unwrap().to_string();
    // SAFETY: as above, not used afterwards.
    unsafe { pt_string_free(raw) };
    Some(serde_json::from_str(&text).unwrap())
}

#[test]
fn the_c_interface_gives_each_links_json_in_utf16_at_every_position() {
    let links = expected();
    let length = TEXT.encode_utf16().count();
    for position in 0..=length {
        // A position inside a surrogate pair stands for the character after it.
        let byte = (0..=TEXT.len())
            .find(|&b| TEXT.is_char_boundary(b) && utf16(b) >= position)
            .unwrap();
        let inside = links
            .iter()
            .find(|l| l.range.start < byte && byte < l.range.end);
        let found = inspect_link(position).unwrap_or_else(|| panic!("NULL at {position}"));
        assert_eq!(found, inside.map_or(Value::Null, json_link), "@{position}");
    }
    assert_eq!(inspect_link(length + 1), None, "outside the text");
    // SAFETY: invalid UTF-8 is refused.
    let bad = unsafe { pt_inspect_link([0xffu8, 0xfe].as_ptr().cast(), 2, 0) };
    assert!(bad.is_null());
}

#[test]
fn label_links_go_to_the_labelled_elements_first_text() {
    let main = "#set heading(numbering: \"1.\")\nSee #link(<sec>)[it], #link(<fig>)[pic], #link(<eq>)[eq], #link(<far>)[far].\n\n= Sec <sec>\n#figure(rect[Inside], caption: [Cap]) <fig>\n$ x + y $ <eq>\n#include \"other.typ\"\n";
    let other = "== Far away <far>\nText.\n";
    let doc = compile_files(&[("main.typ", main), ("other.typ", other)]);
    let place = |name: &str| label_place(&doc.document, &doc.sources, name);
    assert_eq!(place("sec"), Some(("main.typ".into(), at(main, "Sec <"))));
    assert_eq!(place("fig"), Some(("main.typ".into(), at(main, "Inside"))));
    let (path, equation) = place("eq").expect("labelled");
    assert_eq!((path.as_str(), equation), ("main.typ", at(main, "$ x")));
    assert_eq!(place("far"), Some(("other.typ".into(), at(other, "Far"))));
    assert_eq!(place("nowhere"), None);
    assert_eq!(place(""), None);
}
