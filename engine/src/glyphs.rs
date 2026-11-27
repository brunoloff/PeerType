//! The glyphs of a page with their boxes on the page and the source text they came from: what
//! selections on the pages and finding the source under the pointer are built on.

use std::collections::HashMap;
use std::ops::Range;
use std::sync::{Arc, Mutex, OnceLock};

use typst::layout::{Abs, Frame, FrameItem, Point, Transform};
use typst::syntax::{FileId, LinkedNode, Source, Span, SyntaxKind};
use typst::text::{BottomEdge, BottomEdgeMetric, TextEdgeBounds, TextItem, TopEdge, TopEdgeMetric};
use typst_layout::PagedDocument;

use crate::span_pages::SpanPages;

/// A glyph's box on its page, in points from the page's top left, and its place in a source.
#[derive(Debug, Clone, PartialEq)]
pub struct GlyphBox {
    pub left: f64,
    pub right: f64,
    pub top: f64,
    pub bottom: f64,
    pub file: FileId,
    /// The bytes of the source the glyph shows: a character (or ligature) of text, or all of a
    /// symbol's node.
    pub bytes: Range<usize>,
    /// Text can be split between characters; a symbol only before or after.
    pub text: bool,
}

/// The node a glyph span names: its file and bytes, and for text, the bytes its characters
/// start from and end at (a string's content, inside its quotes).
#[derive(Debug, Clone)]
struct Node {
    file: FileId,
    range: Range<usize>,
    text: Option<Range<usize>>,
}

/// Where glyph spans point in the sources, worked out once per span.
/// The nodes of a file by their spans: made once per compile and kept with its result, since
/// every caret, selection and click on the pages needs it and a long text takes a while.
pub struct NodeIndex(HashMap<Span, Node>);

/// The node indexes of a compile's files and the pages of its spans, made as first needed.
#[derive(Default)]
pub struct Indexes {
    nodes: Mutex<HashMap<FileId, Arc<NodeIndex>>>,
    pages: OnceLock<SpanPages>,
}

impl Indexes {
    /// The pages each span shows on; `document` must be the compile's own.
    pub fn pages(&self, document: &PagedDocument) -> &SpanPages {
        self.pages.get_or_init(|| SpanPages::new(document))
    }

    fn of(&self, file: FileId, source: &Source) -> Arc<NodeIndex> {
        let mut known = self
            .nodes
            .lock()
            .unwrap_or_else(|poisoned| poisoned.into_inner());
        known
            .entry(file)
            .or_insert_with(|| {
                let mut nodes = HashMap::new();
                index(&LinkedNode::new(source.root()), file, &mut nodes);
                Arc::new(NodeIndex(nodes))
            })
            .clone()
    }
}

/// Where glyph spans point in the sources.
pub struct Sources<'a> {
    sources: HashMap<FileId, &'a Source>,
    cache: Option<&'a Indexes>,
    own: Indexes,
    indexes: HashMap<FileId, Arc<NodeIndex>>,
    /// Bytes of a source whose glyphs get their own outline's height where it is taller than
    /// the line (big operators in an equation): reading outlines is too slow for every glyph.
    tight: Option<(FileId, Range<usize>)>,
}

impl<'a> Sources<'a> {
    pub fn new(sources: impl IntoIterator<Item = &'a Source>) -> Self {
        Self {
            sources: sources.into_iter().map(|s| (s.id(), s)).collect(),
            cache: None,
            own: Indexes::default(),
            indexes: HashMap::new(),
            tight: None,
        }
    }

    /// Node indexes kept from earlier calls (a compile result's).
    pub fn with_cache(mut self, cache: Option<&'a Indexes>) -> Self {
        self.cache = cache;
        self
    }

    /// Glyphs of these bytes of a file are measured by their outlines too.
    pub fn with_tight(mut self, file: FileId, bytes: Range<usize>) -> Self {
        self.tight = Some((file, bytes));
        self
    }

    fn is_tight(&self, file: FileId, bytes: &Range<usize>) -> bool {
        self.tight.as_ref().is_some_and(|(f, range)| {
            *f == file && bytes.start >= range.start && bytes.end <= range.end
        })
    }

    pub fn get(&self, file: FileId) -> Option<&'a Source> {
        self.sources.get(&file).copied()
    }

    /// The node a span names, from its file's index: Typst's own lookup walks every level's
    /// children, far too slow for each glyph of a long text.
    fn node(&mut self, span: Span) -> Option<Node> {
        let file = span.id()?;
        if !self.indexes.contains_key(&file) {
            let source = *self.sources.get(&file)?;
            let index = self.cache.unwrap_or(&self.own).of(file, source);
            self.indexes.insert(file, index);
        }
        self.indexes.get(&file)?.0.get(&span).cloned()
    }
}

/// Every node of a tree by its span, with what a glyph pointing at it needs.
fn index(node: &LinkedNode, file: FileId, nodes: &mut HashMap<Span, Node>) {
    let range = node.range();
    // A string's glyphs count their offsets from inside its opening quote; a bare URL's from
    // its start, like text.
    let text = match node.kind() {
        SyntaxKind::Text | SyntaxKind::MathText | SyntaxKind::Link => Some(range.clone()),
        SyntaxKind::Str if range.len() >= 2 => Some(range.start + 1..range.end - 1),
        _ => None,
    };
    nodes.insert(node.span(), Node { file, range, text });
    for child in node.children() {
        index(&child, file, nodes);
    }
}

/// Every glyph on a page that comes from one of the sources, in the order laid out.
pub fn glyphs(frame: &Frame, sources: &mut Sources) -> Vec<GlyphBox> {
    let mut out = Vec::new();
    walk(frame, Transform::identity(), sources, &mut out);
    out
}

fn walk(frame: &Frame, transform: Transform, sources: &mut Sources, out: &mut Vec<GlyphBox>) {
    for (pos, item) in frame.items() {
        match item {
            FrameItem::Group(group) => {
                let inner = transform
                    .pre_concat(Transform::translate(pos.x, pos.y))
                    .pre_concat(group.transform);
                walk(&group.frame, inner, sources, out);
            }
            FrameItem::Text(text) => text_glyphs(text, *pos, transform, sources, out),
            _ => {}
        }
    }
}

fn text_glyphs(
    text: &TextItem,
    origin: Point,
    transform: Transform,
    sources: &mut Sources,
    out: &mut Vec<GlyphBox>,
) {
    let metrics = text.font.metrics();
    let (ascender, descender) = (
        metrics.ascender.at(text.size),
        -metrics.descender.at(text.size),
    );
    let mut x = Abs::zero();
    for glyph in &text.glyphs {
        let advance = glyph.x_advance.at(text.size);
        let (span, offset) = glyph.span;
        if let Some(node) = sources.node(span) {
            let bytes = match &node.text {
                Some(text) => {
                    let start = (text.start + usize::from(offset)).min(text.end);
                    start..(start + glyph.range().len().max(1)).min(text.end.max(start + 1))
                }
                None => node.range.clone(),
            };
            // The line's height, or the glyph's own where it is taller (a big operator).
            let (up, down) = if sources.is_tight(node.file, &bytes) {
                let (top, bottom) = text.font.edges(
                    TopEdge::Metric(TopEdgeMetric::Bounds),
                    BottomEdge::Metric(BottomEdgeMetric::Bounds),
                    text.size,
                    TextEdgeBounds::Glyph(glyph.id),
                );
                let lift = glyph.y_offset.at(text.size);
                (ascender.max(top + lift), descender.max(bottom - lift))
            } else {
                (ascender, descender)
            };
            let a = Point::new(origin.x + x, origin.y - up).transform(transform);
            let b = Point::new(origin.x + x + advance, origin.y + down).transform(transform);
            out.push(GlyphBox {
                left: a.x.min(b.x).to_pt(),
                right: a.x.max(b.x).to_pt(),
                top: a.y.min(b.y).to_pt(),
                bottom: a.y.max(b.y).to_pt(),
                file: node.file,
                bytes,
                text: node.text.is_some(),
            });
        }
        x += advance;
    }
}
