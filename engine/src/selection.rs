//! A selection in the source, as the preview draws it on the pages: like a text editor's, not
//! character by character. On each page it runs from where the selection starts to the right
//! edge of the text, covers the whole width of the text down to its last line there, and on
//! that line ends where the selection does.

use std::ops::Range;

use typst::syntax::Source;
use typst_layout::PagedDocument;

use crate::caret::carets_with;
use crate::glyphs::{GlyphBox, Indexes, Sources, glyphs};

/// A rectangle on a page, in points from its top left.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Area {
    pub page: usize,
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
}

/// The areas covering bytes `range` of `source` on the pages: at most three per page.
pub fn selection(document: &PagedDocument, source: &Source, range: Range<usize>) -> Vec<Area> {
    selection_with(document, source, range, None)
}

/// As `selection`, with node indexes kept from earlier calls.
pub fn selection_with(
    document: &PagedDocument,
    source: &Source,
    range: Range<usize>,
    cache: Option<&Indexes>,
) -> Vec<Area> {
    if range.start >= range.end {
        return Vec::new();
    }
    let mut sources = Sources::new([source]).with_cache(cache);
    // Only the pages from the selection's start to its end (all, should either show nowhere).
    let start = carets_with(document, source, range.start, cache)
        .iter()
        .map(|c| c.page)
        .min();
    let end = carets_with(document, source, range.end, cache)
        .iter()
        .map(|c| c.page)
        .max();
    let shown = match (start, end) {
        (Some(start), Some(end)) if start <= end => start..=end,
        _ => 0..=usize::MAX,
    };
    let pages: Vec<(usize, Vec<Line>, Column)> = document
        .pages()
        .iter()
        .enumerate()
        .filter(|(page, _)| shown.contains(page))
        .filter_map(|(page, content)| {
            let all = glyphs(&content.frame, &mut sources);
            let selected: Vec<GlyphBox> = all
                .iter()
                .filter(|glyph| selected(glyph, &range))
                .cloned()
                .collect();
            let lines = lines(selected);
            let column = column(&all, &lines)?;
            Some((page, lines, column))
        })
        .collect();
    let (Some(first), Some(last)) = (pages.first(), pages.last()) else {
        return Vec::new();
    };
    let (first, last) = (first.0, last.0);
    pages
        .iter()
        .flat_map(|(page, lines, column)| shape(*page, lines, *column, *page > first, *page < last))
        .collect()
}

/// The left and right edges of the text a selection covers on a page.
#[derive(Debug, Clone, Copy)]
struct Column {
    left: f64,
    right: f64,
}

/// The extent of all the source's text between the selection's first and last line, so that a
/// selection starting on a short line still reaches the text's right edge. None without lines.
fn column(all: &[GlyphBox], lines: &[Line]) -> Option<Column> {
    let (first, last) = (lines.first()?, lines.last()?);
    let within = |g: &&GlyphBox| (first.top..=last.bottom).contains(&((g.top + g.bottom) / 2.0));
    let inside: Vec<&GlyphBox> = all.iter().filter(within).collect();
    Some(Column {
        left: inside.iter().map(|g| g.left).fold(f64::INFINITY, f64::min),
        right: inside
            .iter()
            .map(|g| g.right)
            .fold(f64::NEG_INFINITY, f64::max),
    })
}

/// Whether a glyph shows selected text: a character starting inside the range, or a symbol
/// overlapping it.
fn selected(glyph: &GlyphBox, range: &Range<usize>) -> bool {
    if glyph.text {
        range.contains(&glyph.bytes.start)
    } else {
        glyph.bytes.start < range.end && glyph.bytes.end > range.start
    }
}

/// A line of selected glyphs: their extent.
#[derive(Debug, Clone, Copy)]
struct Line {
    left: f64,
    right: f64,
    top: f64,
    bottom: f64,
}

/// The glyphs grouped into lines, top to bottom: a glyph whose middle is within a line's height
/// belongs to it.
fn lines(mut glyphs: Vec<GlyphBox>) -> Vec<Line> {
    let middle = |g: &GlyphBox| (g.top + g.bottom) / 2.0;
    glyphs.sort_by(|a, b| middle(a).total_cmp(&middle(b)));
    let mut lines: Vec<Line> = Vec::new();
    for glyph in &glyphs {
        match lines.last_mut() {
            Some(line) if middle(glyph) <= line.bottom => {
                line.left = line.left.min(glyph.left);
                line.right = line.right.max(glyph.right);
                line.top = line.top.min(glyph.top);
                line.bottom = line.bottom.max(glyph.bottom);
            }
            _ => lines.push(Line {
                left: glyph.left,
                right: glyph.right,
                top: glyph.top,
                bottom: glyph.bottom,
            }),
        }
    }
    lines
}

/// A page's areas: the first line from the selection's start (or the left edge, when it began on
/// an earlier page) to the right edge, the full width down to the last line, and the last line
/// from the left edge to the selection's end (or the right edge, when it goes on).
fn shape(
    page: usize,
    lines: &[Line],
    column: Column,
    from_before: bool,
    goes_on: bool,
) -> Vec<Area> {
    let (Some(first), Some(last)) = (lines.first(), lines.last()) else {
        return Vec::new();
    };
    let (left, right) = (column.left, column.right);
    let start = if from_before { left } else { first.left };
    let end = if goes_on { right } else { last.right };
    let area = |x0: f64, x1: f64, y0: f64, y1: f64| Area {
        page,
        x: x0,
        y: y0,
        width: x1 - x0,
        height: y1 - y0,
    };
    if lines.len() == 1 {
        return vec![area(start, end, first.top, first.bottom)];
    }
    // Lines set close together may overlap: they then meet halfway.
    let (first_bottom, last_top) = if first.bottom > last.top {
        let middle = (first.bottom + last.top) / 2.0;
        (middle, middle)
    } else {
        (first.bottom, last.top)
    };
    let mut areas = vec![area(start, right, first.top, first_bottom)];
    if last_top > first_bottom {
        areas.push(area(left, right, first_bottom, last_top));
    }
    areas.push(area(left, end, last_top, last.bottom));
    areas
}
