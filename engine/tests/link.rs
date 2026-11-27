//! Finding the link around a place, for the preview's link card.

use peertype_typst::link::{Link, link_at};
use typst::syntax::Source;

fn at(text: &str, cursor: usize) -> Option<Link> {
    link_at(&Source::detached(text), cursor)
}

fn part<'a>(text: &'a str, range: &std::ops::Range<usize>) -> &'a str {
    &text[range.clone()]
}

#[test]
fn a_link_call_gives_its_target_and_text() {
    let text = "See #link(\"https://typst.app\")[the docs] now.";
    let link = at(text, text.find("docs").unwrap()).expect("in the link");
    assert_eq!(
        part(text, &link.range),
        "#link(\"https://typst.app\")[the docs]"
    );
    assert_eq!(part(text, &link.target), "\"https://typst.app\"");
    assert_eq!(part(text, link.body.as_ref().unwrap()), "the docs");
    assert!(at(text, text.find("now").unwrap()).is_none());
    assert!(at(text, 0).is_none());
}

#[test]
fn a_label_link_and_a_bare_url() {
    let text = "Lemma~#link(<zzt87>)[E.4] and https://example.org here";
    let label = at(text, text.find("E.4").unwrap() + 1).expect("in the label link");
    assert_eq!(part(text, &label.target), "<zzt87>");
    let bare = at(text, text.find("example").unwrap()).expect("in the URL");
    assert_eq!(part(text, &bare.target), "https://example.org");
    assert_eq!(bare.body, None);
}

#[test]
fn a_link_without_text_has_no_body() {
    let text = "Go to #link(\"https://a.b\") please";
    let link = at(text, text.find("a.b").unwrap()).expect("in the link");
    assert_eq!(link.body, None);
    assert_eq!(part(text, &link.range), "#link(\"https://a.b\")");
}
