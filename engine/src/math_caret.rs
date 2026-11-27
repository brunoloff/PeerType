//! Carets inside an equation. Math puts glyphs anywhere (limits under a sum, subscripts, big
//! operators whose glyph stands for a whole expression like `times.big.o`) and much of its
//! source draws nothing (`_`, `(`, `)`), so the caret goes to the visible edge nearest in the
//! source: every glyph's node has a left edge at its start and a right edge at its end, and text
//! has edges between its characters. Only opening syntax (`(`, `"`, `_`, `^`) between the cursor
//! and the next edge joins the cursor to it (`I_|("x")` stands before the x), only closing
//! syntax to the edge before; otherwise the nearer edge wins, the next one on a tie.

use std::collections::HashMap;
use std::ops::Range;

use typst::syntax::Source;
use typst_layout::PagedDocument;

use crate::caret::Caret;
use crate::glyphs::{GlyphBox, Indexes, Sources, glyphs};

/// A place a caret can stand: a source position, the caret drawn there, and whether it is a
/// glyph's left edge (the start of what follows) or its right edge (the end of what precedes).
struct Edge {
    position: usize,
    caret: Caret,
    left: bool,
}

const OPENING: &str = "([{\"_^";
const CLOSING: &str = ")]}\"";

/// The carets for byte `cursor` inside the equation `range`; empty when it shows nowhere.
pub fn math_carets(
    document: &PagedDocument,
    source: &Source,
    range: Range<usize>,
    cursor: usize,
    cache: Option<&Indexes>,
) -> Vec<Caret> {
    let mut sources = Sources::new([source])
        .with_cache(cache)
        .with_tight(source.id(), range.clone());
    let mut edges = Vec::new();
    for (page, content) in document.pages().iter().enumerate() {
        let inside: Vec<GlyphBox> = glyphs(&content.frame, &mut sources)
            .into_iter()
            .filter(|g| g.bytes.start >= range.start && g.bytes.end <= range.end)
            .collect();
        edges.extend(edges_of(page, &inside));
    }
    let before = edges
        .iter()
        .map(|e| e.position)
        .filter(|&p| p <= cursor)
        .max();
    let after = edges
        .iter()
        .map(|e| e.position)
        .filter(|&p| p >= cursor)
        .min();
    let only = |range: Range<usize>, set: &str| {
        source.text().get(range).is_some_and(|between| {
            between
                .chars()
                .all(|c| c.is_whitespace() || set.contains(c))
        })
    };
    // The chosen position, and whether the caret stands at the start of what follows it.
    let (position, left) = match (before, after) {
        (_, Some(next)) if next == cursor => (next, true),
        (Some(previous), _) if previous == cursor => (previous, false),
        (_, Some(next)) if only(cursor..next, OPENING) => (next, true),
        (Some(previous), _) if only(previous..cursor, CLOSING) => (previous, false),
        (Some(previous), Some(next)) if cursor - previous < next - cursor => (previous, false),
        (_, Some(next)) => (next, true),
        (Some(previous), None) => (previous, false),
        (None, None) => return Vec::new(),
    };
    let at: Vec<&Edge> = edges.iter().filter(|e| e.position == position).collect();
    // Prefer the edges facing the cursor's side; take the others when there are none.
    let facing: Vec<&Edge> = at.iter().copied().filter(|e| e.left == left).collect();
    let chosen = if facing.is_empty() { at } else { facing };
    let mut found: Vec<Caret> = chosen.into_iter().map(|e| e.caret).collect();
    found.dedup_by(|a, b| {
        a.page == b.page && (a.x - b.x).abs() < 0.01 && (a.top - b.top).abs() < 0.01
    });
    found
}

/// The edges a page's glyphs offer: each text character's two sides, and each symbol node's
/// outer sides (its glyphs taken together).
fn edges_of(page: usize, glyphs: &[GlyphBox]) -> Vec<Edge> {
    let caret = |x: f64, g: &GlyphBox| Caret {
        page,
        x,
        top: g.top,
        height: g.bottom - g.top,
        exact: true,
    };
    let mut edges = Vec::new();
    let mut symbols: HashMap<(usize, usize), (&GlyphBox, &GlyphBox)> = HashMap::new();
    for glyph in glyphs {
        if glyph.text {
            edges.push(Edge {
                position: glyph.bytes.start,
                caret: caret(glyph.left, glyph),
                left: true,
            });
            edges.push(Edge {
                position: glyph.bytes.end,
                caret: caret(glyph.right, glyph),
                left: false,
            });
            continue;
        }
        let ends = symbols
            .entry((glyph.bytes.start, glyph.bytes.end))
            .or_insert((glyph, glyph));
        if glyph.left < ends.0.left {
            ends.0 = glyph;
        }
        if glyph.right > ends.1.right {
            ends.1 = glyph;
        }
    }
    for ((start, end), (first, last)) in symbols {
        edges.push(Edge {
            position: start,
            caret: caret(first.left, first),
            left: true,
        });
        edges.push(Edge {
            position: end,
            caret: caret(last.right, last),
            left: false,
        });
    }
    edges
}
