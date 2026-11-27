//! Carets where what was just typed shows nothing yet: spaces after a word at the end of a line
//! (a word processor's cursor moves on over them), and Enter or a line break with nothing on the
//! new line yet (the cursor goes to its start).

use typst::syntax::{LinkedNode, Source};
use typst_layout::PagedDocument;

use crate::caret::{Caret, carets_here};
use crate::format;
use crate::glyphs::Indexes;
use crate::line_caret::{self, Break};

/// A space as wide as this share of a caret's height (the line's): about a quarter of an em.
const SPACE_PER_HEIGHT: f64 = 0.27;

/// Just after a paragraph or line break with nothing shown at the cursor yet, or in a list item
/// with no text yet: the start of the next line.
pub(crate) fn after_break(
    document: &PagedDocument,
    source: &Source,
    cursor: usize,
    cache: Option<&Indexes>,
) -> Option<Vec<Caret>> {
    let (end, kind, indent) = match line_caret::break_before(source, cursor) {
        Some((end, kind)) => (end, kind, None),
        None => {
            let (end, previous) = line_caret::empty_item(source, cursor)?;
            let kind = previous.map_or(Break::Paragraph, |_| Break::Line);
            let indent = previous
                .and_then(|start| carets_here(document, source, start, cache).first().copied());
            (end, kind, indent.map(|c| c.x))
        }
    };
    let ends = carets_here(document, source, end, cache);
    (!ends.is_empty()).then(|| {
        ends.into_iter()
            .map(|caret| line_caret::below(document, caret, kind))
            .map(|caret| Caret {
                x: indent.unwrap_or(caret.x),
                ..caret
            })
            .collect()
    })
}

/// After spaces in markup that show nothing yet (typed at the end of a line or paragraph): a
/// space further on than the text before them, when that text shows.
pub(crate) fn after_spaces(
    document: &PagedDocument,
    source: &Source,
    cursor: usize,
    cache: Option<&Indexes>,
    found: Vec<Caret>,
) -> Vec<Caret> {
    let before = source.text().get(..cursor).unwrap_or_default();
    let spaces = before.len() - before.trim_end_matches([' ', '\t']).len();
    if spaces == 0 || !in_markup(source, cursor) {
        return found;
    }
    let word = carets_here(document, source, cursor - spaces, cache);
    // Where the spaces show (between words), the caret is already past them.
    let moved = found
        .iter()
        .any(|f| f.exact && !word.iter().any(|w| same_place(f, w)));
    if moved || word.is_empty() || !word.iter().all(|w| w.exact) {
        return found;
    }
    word.into_iter()
        .map(|caret| Caret {
            x: caret.x + caret.height * SPACE_PER_HEIGHT,
            ..caret
        })
        .collect()
}

/// Whether the space before the cursor is markup's (not code's, nor math's).
fn in_markup(source: &Source, cursor: usize) -> bool {
    let root = LinkedNode::new(source.root());
    format::mode_of(&format::ancestors(&root, cursor)) == format::Mode::Markup
}

fn same_place(a: &Caret, b: &Caret) -> bool {
    a.page == b.page && (a.x - b.x).abs() < 0.01 && (a.top - b.top).abs() < 0.01
}
