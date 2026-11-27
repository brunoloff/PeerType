//! Where a place in the source shows on the pages: the caret the preview draws for a cursor.
//!
//! Every glyph Typst lays out remembers the syntax node it came from and its byte offset in
//! it, which is how a click on a page finds the source. This goes the other way.

use std::collections::HashMap;

use typst::layout::{Abs, Frame, FrameItem, Point, Transform};
use typst::syntax::{LinkedNode, Side, Source, Span, SyntaxKind};
use typst::text::TextItem;
use typst_layout::PagedDocument;

use crate::equation::equation_at;
use crate::glyphs::Indexes;
use crate::line_caret;
use crate::math_caret::math_carets;
use crate::pending_caret as pending;

/// A caret on a page, in points from the page's top left corner.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Caret {
    pub page: usize,
    pub x: f64,
    pub top: f64,
    pub height: f64,
    /// False when the place itself shows nothing (code, markup) and the caret stands at the
    /// nearest text instead.
    pub exact: bool,
}

/// At most this many carets, for text shown many times over (a running header).
const MAX_CARETS: usize = 32;
/// How many text nodes before and after a place that shows nothing are tried.
const NEIGHBOURS: usize = 64;

/// Where byte `cursor` of `source` shows in `document`: between two characters of text, or
/// before or after a symbol (math, a shorthand, a bare URL's characters). A place that shows
/// nothing gives the end of the text before it, or else the start of the text after it, not
/// exact; a heading's or list item's marker gives the start of its text, and the `*` or `_` of
/// strong or emphasised text the edge of the text inside, exactly. Empty when nothing shows.
///
/// Spaces just typed after a word draw nothing at the end of a line or paragraph, yet the cursor
/// after them should have moved, as in a word processor: there it stands a space further on.
/// Likewise after a paragraph or line break, or in a list item, with nothing after it yet: at the
/// next line's start (see `pending_caret`).
pub fn carets(document: &PagedDocument, source: &Source, cursor: usize) -> Vec<Caret> {
    carets_with(document, source, cursor, None)
}

/// As `carets`, with node indexes kept from earlier calls (used in equations).
pub fn carets_with(
    document: &PagedDocument,
    source: &Source,
    cursor: usize,
    cache: Option<&Indexes>,
) -> Vec<Caret> {
    let found = carets_here(document, source, cursor, cache);
    if found.iter().any(|c| c.exact) {
        return pending::after_spaces(document, source, cursor, cache, found);
    }
    pending::after_break(document, source, cursor, cache)
        .unwrap_or_else(|| pending::after_spaces(document, source, cursor, cache, found))
}

/// The carets of what shows at the cursor itself, or of the text nearest to it.
pub(crate) fn carets_here(
    document: &PagedDocument,
    source: &Source,
    cursor: usize,
    cache: Option<&Indexes>,
) -> Vec<Caret> {
    // In an equation, or right at its edges.
    let equation = equation_at(source, cursor)
        .or_else(|| equation_at(source, cursor + 1).filter(|e| e.range.start == cursor))
        .or_else(|| {
            let found = equation_at(source, cursor.checked_sub(1)?)?;
            (found.range.end == cursor).then_some(found)
        });
    if let Some(equation) = equation {
        let found = math_carets(document, source, equation.range, cursor, cache);
        if !found.is_empty() {
            return found;
        }
    }
    let root = LinkedNode::new(source.root());
    let leaves: Vec<LinkedNode> = [Side::After, Side::Before]
        .into_iter()
        .filter_map(|side| root.leaf_at(cursor, side))
        .collect();
    let here: Vec<Target> = leaves
        .iter()
        .map(|leaf| Target::new(leaf, cursor))
        .collect();
    let found = best(find(document, &here, cache), Order::RankFirst);
    if !found.is_empty() {
        return found;
    }
    let enclosed: Vec<Target> = leaves.iter().filter_map(enclosed).collect();
    let found = best(find(document, &enclosed, cache), Order::NearestFirst);
    if !found.is_empty() {
        return found;
    }
    let Some(leaf) = leaves.first() else {
        return Vec::new();
    };
    let next_first = leaves.iter().any(line_caret::is_marker);
    let nearby = neighbours(leaf, next_first);
    let mut found = best(find(document, &nearby, cache), Order::NearestFirst);
    for caret in &mut found {
        caret.exact = false;
    }
    found
}

/// A syntax node whose glyphs are looked for, and the cursor's place in it.
struct Target {
    span: Span,
    start: usize,
    end: usize,
    cursor: usize,
    /// Text is placed between its characters; anything else before or after all of it.
    text: bool,
}

impl Target {
    fn new(node: &LinkedNode, cursor: usize) -> Self {
        let range = node.range();
        Self {
            span: node.span(),
            start: range.start,
            end: range.end,
            cursor,
            text: is_text(node.kind()),
        }
    }

    /// For a symbol: whether the cursor is nearer its start than its end.
    fn before(&self) -> bool {
        self.cursor - self.start.min(self.cursor) <= self.end.saturating_sub(self.cursor)
    }
}

/// The text nodes around a node that shows nothing, nearest first: the end of each one before
/// it, then the start of each one after it (the other way round with `next_first`).
fn neighbours<'a>(leaf: &LinkedNode<'a>, next_first: bool) -> Vec<Target> {
    let around = |step: fn(&LinkedNode<'a>) -> Option<LinkedNode<'a>>, end: bool| {
        let mut found = Vec::new();
        let mut node = step(leaf);
        while let Some(current) = node.filter(|_| found.len() < NEIGHBOURS) {
            if is_text(current.kind()) {
                let range = current.range();
                found.push(Target::new(
                    &current,
                    if end { range.end } else { range.start },
                ));
            }
            node = step(&current);
        }
        found
    };
    let before = around(LinkedNode::prev_leaf, true);
    let after = around(LinkedNode::next_leaf, false);
    let (mut first, mut second) = if next_first {
        (after, before)
    } else {
        (before, after)
    };
    first.append(&mut second);
    first
}

/// For a delimiter of strong or emphasised text (`*`, `_`), which stands right at the text it
/// encloses: the start of the first text inside, or the end of the last.
fn enclosed(leaf: &LinkedNode) -> Option<Target> {
    let parent = leaf.parent()?;
    let delimiter = matches!(leaf.kind(), SyntaxKind::Star | SyntaxKind::Underscore);
    if !delimiter || !matches!(parent.kind(), SyntaxKind::Strong | SyntaxKind::Emph) {
        return None;
    }
    let mut texts = Vec::new();
    texts_in(parent, &mut texts);
    if leaf.prev_sibling_with_trivia().is_none() {
        let first = texts.first()?;
        Some(Target::new(first, first.range().start))
    } else {
        let last = texts.last()?;
        Some(Target::new(last, last.range().end))
    }
}

/// The text nodes inside a node, in order.
fn texts_in<'a>(node: &LinkedNode<'a>, out: &mut Vec<LinkedNode<'a>>) {
    if is_text(node.kind()) {
        out.push(node.clone());
    }
    for child in node.children() {
        texts_in(&child, out);
    }
}

/// Nodes whose glyphs are their characters, one after another: text, and a bare URL.
fn is_text(kind: SyntaxKind) -> bool {
    matches!(
        kind,
        SyntaxKind::Text | SyntaxKind::MathText | SyntaxKind::Link
    )
}

/// Where in a glyph of the target's node the caret goes, and how well it fits: text between
/// its characters, a symbol at its first glyph's left or last glyph's right edge.
fn place(
    target: &Target,
    len: usize,
    offset: u16,
    x: Abs,
    advance: Abs,
    (first, last): (bool, bool),
) -> Option<(u8, Abs)> {
    if !target.text {
        return if target.before() {
            first.then_some((1, x))
        } else {
            last.then_some((1, x + advance))
        };
    }
    let start = target.start + usize::from(offset);
    let len = len.max(1);
    if (start..start + len).contains(&target.cursor) {
        let part = (target.cursor - start) as f64 / len as f64;
        Some((3, x + advance * part))
    } else if target.cursor == start + len {
        Some((2, x + advance))
    } else {
        None
    }
}

/// A caret found for a target: how well it fits (a glyph the cursor is in beats the end of
/// one, which beats a symbol's edge) and which target it is for.
struct Hit {
    target: usize,
    rank: u8,
    caret: Caret,
}

enum Order {
    RankFirst,
    NearestFirst,
}

/// The carets of the best hits: every place the best target and rank show.
fn best(mut hits: Vec<Hit>, order: Order) -> Vec<Caret> {
    let key = |hit: &Hit| match order {
        Order::RankFirst => (usize::from(u8::MAX - hit.rank), hit.target),
        Order::NearestFirst => (hit.target, usize::from(u8::MAX - hit.rank)),
    };
    let Some(top) = hits.iter().map(key).min() else {
        return Vec::new();
    };
    hits.retain(|hit| key(hit) == top);
    hits.truncate(MAX_CARETS);
    hits.into_iter().map(|hit| hit.caret).collect()
}

/// Every glyph of the targets' nodes, over all pages.
fn find(document: &PagedDocument, targets: &[Target], cache: Option<&Indexes>) -> Vec<Hit> {
    let mut by_span: HashMap<Span, Vec<usize>> = HashMap::new();
    for (index, target) in targets.iter().enumerate() {
        if !target.span.is_detached() {
            by_span.entry(target.span).or_default().push(index);
        }
    }
    let mut search = Search {
        targets,
        by_span,
        hits: Vec::new(),
        page: 0,
    };
    let pages: Vec<usize> = match cache {
        Some(cache) => cache.pages(document).of(search.by_span.keys().copied()),
        None => (0..document.pages().len()).collect(),
    };
    for page in pages {
        search.page = page;
        let frame = &document.pages()[page].frame;
        search.frame(frame, Transform::identity());
    }
    search.hits
}

struct Search<'a> {
    targets: &'a [Target],
    by_span: HashMap<Span, Vec<usize>>,
    hits: Vec<Hit>,
    page: usize,
}

impl Search<'_> {
    fn frame(&mut self, frame: &Frame, transform: Transform) {
        for (pos, item) in frame.items() {
            match item {
                FrameItem::Group(group) => {
                    let inner = transform
                        .pre_concat(Transform::translate(pos.x, pos.y))
                        .pre_concat(group.transform);
                    self.frame(&group.frame, inner);
                }
                FrameItem::Text(text) => self.text(text, *pos, transform),
                _ => {}
            }
        }
    }

    fn text(&mut self, text: &TextItem, origin: Point, transform: Transform) {
        let mut x = Abs::zero();
        for (index, glyph) in text.glyphs.iter().enumerate() {
            let advance = glyph.x_advance.at(text.size);
            let (span, offset) = glyph.span;
            if let Some(indices) = self.by_span.get(&span) {
                let same = |other: Option<usize>| {
                    other.and_then(|i| text.glyphs.get(i)).map(|g| g.span.0) == Some(span)
                };
                let first = !same(index.checked_sub(1));
                let last = !same(Some(index + 1));
                for &target_index in indices {
                    let target = &self.targets[target_index];
                    let edges = (first, last);
                    let place = place(target, glyph.range().len(), offset, x, advance, edges);
                    if let Some((rank, at)) = place {
                        let caret = self.caret(text, origin + Point::with_x(at), transform);
                        self.hits.push(Hit {
                            target: target_index,
                            rank,
                            caret,
                        });
                    }
                }
            }
            x += advance;
        }
    }

    /// A caret through the text's line at a point on its baseline.
    fn caret(&self, text: &TextItem, baseline: Point, transform: Transform) -> Caret {
        let metrics = text.font.metrics();
        let top = Point::new(baseline.x, baseline.y - metrics.ascender.at(text.size));
        let bottom = Point::new(baseline.x, baseline.y - metrics.descender.at(text.size));
        let (top, bottom) = (top.transform(transform), bottom.transform(transform));
        Caret {
            page: self.page,
            x: top.x.to_pt(),
            top: top.y.min(bottom.y).to_pt(),
            height: (bottom.y - top.y).abs().to_pt(),
            exact: true,
        }
    }
}
