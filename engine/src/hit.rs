//! The place in the source under a point on a page: where a click puts the cursor and where a
//! selection made on the pages runs to. Unlike Typst's own jump, a point beside the text (in a
//! margin, between lines) gives the nearest text, so that a selection can be dragged anywhere.

use typst::syntax::FileId;
use typst_layout::PagedDocument;

use crate::glyphs::{GlyphBox, Sources, glyphs};

/// A byte of a source file.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Hit {
    pub file: FileId,
    pub byte: usize,
    /// Whether the point is on the glyph itself, not only nearest to it.
    pub exact: bool,
}

/// The source position nearest to (x, y) on a page, in points from its top left: before or
/// after the glyph there, whichever side is nearer. None when the page shows no source text.
pub fn position_at(
    document: &PagedDocument,
    sources: &mut Sources,
    page: usize,
    x: f64,
    y: f64,
) -> Option<Hit> {
    let content = document.pages().get(page)?;
    let found = glyphs(&content.frame, sources);
    // Nearest line first, then nearest along it.
    let distance = |glyph: &GlyphBox| {
        (
            outside(y, glyph.top, glyph.bottom),
            outside(x, glyph.left, glyph.right),
        )
    };
    let glyph = found.iter().min_by(|a, b| {
        distance(a)
            .partial_cmp(&distance(b))
            .unwrap_or(std::cmp::Ordering::Equal)
    })?;
    // Beyond a space that ends a line, its far side would be the next line's start.
    let space = sources
        .get(glyph.file)
        .and_then(|source| source.text().get(glyph.bytes.clone()))
        .is_some_and(|text| text.trim().is_empty());
    let before = x < (glyph.left + glyph.right) / 2.0 || (space && x > glyph.right);
    Some(Hit {
        file: glyph.file,
        byte: if before {
            glyph.bytes.start
        } else {
            glyph.bytes.end
        },
        exact: distance(glyph) == (0.0, 0.0),
    })
}

/// How far a coordinate is outside [low, high]; 0 inside.
fn outside(value: f64, low: f64, high: f64) -> f64 {
    (low - value).max(value - high).max(0.0)
}
