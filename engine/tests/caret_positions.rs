//! Page carets at every kind of place in a document (CU-02, CU-03, CU-04, CP-13).

mod common;

use common::{CHAPTER, Doc, RICH, at, boundaries_in, rich, same_place, text_leaves};
use peertype_typst::caret::Caret;

/// A place: `offset` bytes after where `needle` starts.
type Place = (&'static str, usize);

/// What a place's caret must be.
struct Case {
    place: Place,
    exact: bool,
    page: usize,
    /// The caret must stand where this place's does.
    like: Option<Place>,
}

const fn case(place: Place, exact: bool, page: usize, like: Option<Place>) -> Case {
    Case {
        place,
        exact,
        page,
        like,
    }
}

const MAIN_CASES: &[Case] = &[
    case(("#set page", 0), false, 0, None),
    // Spaces in code draw nothing and do not move the caret (CU-03, not CU-04).
    case(("page(width", 0), false, 0, Some(("#set page", 4))),
    case(("12cm", 0), false, 0, Some(("#set page", 4))),
    case(("[Ada]", 0), false, 0, Some(("= [Ada]", 0))),
    case(("Ada]", 1), true, 0, None),
    // A heading's marker belongs with its text.
    case(("= Intro", 0), false, 0, Some(("Intro", 0))),
    case(("= Intro", 1), false, 0, Some(("Intro", 0))),
    case(("Intro", 0), true, 0, None),
    case(("<intro>\n", 3), false, 0, Some(("Intro", 5))),
    case(("Plain", 0), true, 0, None),
    case(("*strong", 0), true, 0, Some(("strong words", 0))),
    case(("strong words", 7), true, 0, None),
    case(("words*", 6), true, 0, Some(("words*", 5))),
    case(("_emph", 0), true, 0, Some(("emph words", 0))),
    case(("`raw", 0), true, 0, Some(("raw code", 0))),
    case(("raw code", 4), true, 0, None),
    case(("ünïcödé", 2), true, 0, None),
    case(("😀", 4), true, 0, None),
    case(("emoji.", 6), true, 0, None),
    case(("- first", 0), false, 0, Some(("first item", 0))),
    case(("- first", 2), true, 0, None),
    case(("- second", 1), false, 0, Some(("second", 0))),
    case(("*item*", 1), true, 0, Some(("item*", 0))),
    case(("+ numbered", 1), false, 0, Some(("numbered", 0))),
    case(("link(\"https", 2), false, 0, Some(("See #", 3))),
    case(("typst.app", 3), false, 0, Some(("See #", 3))),
    case(("the docs", 4), true, 0, None),
    case(("<intro>)", 3), false, 0, Some(("], #link", 2))),
    case(("back]", 2), true, 0, None),
    case(("example.org", 3), true, 0, None),
    case(("@intro and", 3), false, 0, Some(("to @", 2))),
    case(("#name", 3), false, 0, Some(("Hello #", 5))),
    case(("#h(1em)", 3), false, 0, Some(("again.", 6))),
    case(("After", 0), true, 0, None),
    case(("<eq>", 2), false, 1, None),
    case(("rect[Box]", 2), false, 1, None),
    case(("Box", 1), true, 1, None),
    case(("A caption", 2), true, 1, None),
    case(("#include", 3), false, 1, Some(("caption]", 7))),
    case(("Final", 0), true, 1, None),
];

const CHAPTER_CASES: &[Case] = &[
    case(("== Chapter", 0), false, 1, Some(("Chapter", 0))),
    case(("Chapter", 0), true, 1, None),
    case(("Chapter", 7), true, 1, None),
    case(("Included", 3), true, 1, None),
];

fn byte(text: &str, (needle, offset): Place) -> usize {
    at(text, needle) + offset
}

fn check(doc: &Doc, path: &str, text: &str, case: &Case) {
    let where_ = format!("{path} at {:?}", case.place);
    let found = doc.carets(path, byte(text, case.place));
    assert!(!found.is_empty(), "{where_}: no caret");
    for caret in &found {
        assert_eq!(caret.exact, case.exact, "{where_}: {caret:?}");
        assert_eq!(caret.page, case.page, "{where_}: {caret:?}");
        assert!(
            caret.height > 5.0 && caret.height < 30.0,
            "{where_}: {caret:?}"
        );
    }
    // Where the line's fonts differ (raw text), carets at one place may differ in height.
    let same_x = |a: &Caret, b: &Caret| a.page == b.page && (a.x - b.x).abs() < 0.01;
    if let Some(like) = case.like {
        let other = doc.carets(path, byte(text, like));
        assert!(
            found.iter().all(|f| other.iter().any(|o| same_x(f, o))),
            "{where_}: {found:?} is not where {like:?} is: {other:?}"
        );
    }
}

#[test]
fn places_of_every_kind_have_the_expected_carets() {
    let doc = rich();
    for case in MAIN_CASES {
        check(&doc, "main.typ", RICH, case);
    }
    for case in CHAPTER_CASES {
        check(&doc, "chapter.typ", CHAPTER, case);
    }
}

#[test]
fn the_ends_of_the_files_stand_at_their_last_text() {
    let doc = rich();
    let end = doc.one("main.typ", RICH.len());
    assert!(!end.exact);
    assert!(same_place(
        &end,
        &doc.one("main.typ", at(RICH, "words.\n") + 6)
    ));
    let start = doc.one("main.typ", 0);
    assert!(!start.exact, "code at the start shows nothing: {start:?}");
    // The included file's last newline is the space between its text and the next.
    let chapter = doc.one("chapter.typ", CHAPTER.len());
    let here = doc.one("chapter.typ", at(CHAPTER, "here.") + 5);
    assert!(
        chapter.exact && chapter.page == 1 && chapter.x > here.x,
        "{chapter:?}"
    );
}

/// Every character boundary of every shown text leaf has exact carets on the leaf's pages.
#[test]
fn every_place_in_shown_text_has_an_exact_caret_on_its_page() {
    let doc = rich();
    for path in ["main.typ", "chapter.typ"] {
        let source = doc.source(path);
        for leaf in text_leaves(source).iter().filter(|l| !l.math) {
            let pages = doc.pages_of(leaf.span);
            assert!(!pages.is_empty(), "{path} {:?} shows nowhere", leaf.range);
            for cursor in boundaries_in(source.text(), &leaf.range) {
                let found = doc.carets(path, cursor);
                assert!(!found.is_empty(), "{path}@{cursor}");
                for caret in &found {
                    assert!(caret.exact, "{path}@{cursor}: {caret:?}");
                    assert!(pages.contains(&caret.page), "{path}@{cursor}: {caret:?}");
                }
            }
        }
    }
}

/// Lines of RICH that fit on one line of the page, without math.
const LINES: &[&str] = &[
    "Plain text with *strong words*, _emph words_ and `raw code` here.",
    "A line with ünïcödé — and 😀 emoji.",
    "See #link(\"https://typst.app\")[the docs], #link(<intro>)[back] and https://example.org now.",
];

/// Along a line, exact carets never go back and move on over each letter; faded carets (code)
/// stand at the end of the text before them.
#[test]
fn carets_never_go_back_along_a_line_and_move_inside_text() {
    let doc = rich();
    for line in LINES {
        let start = at(RICH, line);
        let range = start..start + line.len();
        let carets: Vec<_> = boundaries_in(RICH, &range)
            .into_iter()
            .map(|cursor| (cursor, doc.one("main.typ", cursor)))
            .filter(|(_, caret)| caret.exact)
            .collect();
        assert!(carets.len() > line.chars().count() / 2, "{line}");
        for pair in carets.windows(2) {
            let ((a, first), (b, second)) = (pair[0], pair[1]);
            let middle = |c: &Caret| c.top + c.height / 2.0;
            let tall = first.height.max(second.height);
            let one_line = (middle(&first) - middle(&second)).abs() < tall / 2.0;
            assert!(one_line, "{a}..{b}: {first:?} {second:?}");
            assert!(second.x >= first.x - 0.01, "{a}..{b}: {first:?} {second:?}");
            if RICH[a..b].chars().all(char::is_alphanumeric) {
                assert!(second.x > first.x, "{a}..{b}: {first:?} {second:?}");
            }
        }
    }
}
