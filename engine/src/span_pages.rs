//! Which pages show the glyphs of each syntax node: made once per compile, so that finding a
//! place on the pages looks at its own page or two rather than every page of a long document.

use std::collections::HashMap;

use typst::layout::{Frame, FrameItem};
use typst::syntax::Span;
use typst_layout::PagedDocument;

/// The pages (in order, each once) on which each span's glyphs show.
#[derive(Debug, Default)]
pub struct SpanPages(HashMap<Span, Vec<usize>>);

impl SpanPages {
    pub fn new(document: &PagedDocument) -> Self {
        let mut pages = Self::default();
        for (page, content) in document.pages().iter().enumerate() {
            pages.frame(&content.frame, page);
        }
        pages
    }

    fn frame(&mut self, frame: &Frame, page: usize) {
        for (_, item) in frame.items() {
            match item {
                FrameItem::Group(group) => self.frame(&group.frame, page),
                FrameItem::Text(text) => {
                    for glyph in &text.glyphs {
                        let on = self.0.entry(glyph.span.0).or_default();
                        if on.last() != Some(&page) {
                            on.push(page);
                        }
                    }
                }
                _ => {}
            }
        }
    }

    /// The pages showing any of these spans, in order, each once.
    pub fn of(&self, spans: impl IntoIterator<Item = Span>) -> Vec<usize> {
        let mut pages: Vec<usize> = spans
            .into_iter()
            .filter_map(|span| self.0.get(&span))
            .flatten()
            .copied()
            .collect();
        pages.sort_unstable();
        pages.dedup();
        pages
    }
}
