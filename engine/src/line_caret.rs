//! The caret after a break that draws nothing yet: Enter at the end of a paragraph (a blank line
//! in the source) or a line break (`\`) with nothing after it. As in a word processor, the cursor
//! should stand at the start of the new line, though Typst draws no empty paragraph or line.
//! Likewise in a list item just begun (Enter in a list): its text starts on the next line.

use typst::layout::{Frame, FrameItem, Point, Transform};
use typst::syntax::{LinkedNode, Side, Source, SyntaxKind};
use typst_layout::PagedDocument;

use crate::caret::Caret;
use crate::label_place::first_text;

/// The kind of break before the cursor.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Break {
    Line,
    Paragraph,
}

/// From one line's top to the next, in caret heights (the font's ascender to descender, about
/// 1.1 em): a line's cap height and Typst's leading (0.65 em), and with a paragraph's spacing
/// (1.2 em) instead of the leading.
const LINE_PER_HEIGHT: f64 = 1.23;
const PARAGRAPH_PER_HEIGHT: f64 = 1.73;

/// The break the cursor stands after in markup (it may be inside the whitespace that follows, as
/// when Enter was pressed before a newline), and where the text before it ends.
pub fn break_before(source: &Source, cursor: usize) -> Option<(usize, Break)> {
    let root = LinkedNode::new(source.root());
    let leaf = root.leaf_at(cursor, Side::Before)?;
    let start = leaf.range().start;
    match leaf.kind() {
        SyntaxKind::Parbreak => {
            let newlines = source.text().get(start..cursor)?.matches('\n').count();
            // A list item or heading whose text already shows starts the next line itself, when
            // the cursor is right before it (no more newlines between them).
            let rest = source.text().get(cursor..leaf.range().end)?;
            let shown = !rest.contains('\n')
                && leaf
                    .next_leaf()
                    .and_then(|next| item_of(&next))
                    .is_some_and(|item| first_text(&item).is_some());
            (newlines >= 2 && !shown).then_some((start, Break::Paragraph))
        }
        SyntaxKind::Linebreak if leaf.range().end == cursor => Some((start, Break::Line)),
        SyntaxKind::Space => {
            let previous = leaf.prev_leaf()?;
            (previous.kind() == SyntaxKind::Linebreak)
                .then(|| (previous.range().start, Break::Line))
        }
        _ => None,
    }
}

/// Whether a leaf is a heading's or list item's marker, or the space after one: what it begins
/// shows after it, so a caret there belongs with the text that follows, not the text before.
pub fn is_marker(leaf: &LinkedNode) -> bool {
    let marker = |node: &LinkedNode| {
        matches!(
            node.kind(),
            SyntaxKind::HeadingMarker
                | SyntaxKind::ListMarker
                | SyntaxKind::EnumMarker
                | SyntaxKind::TermMarker
        )
    };
    marker(leaf)
        || (leaf.kind() == SyntaxKind::Space && leaf.prev_leaf().is_some_and(|p| marker(&p)))
}

/// A list item (or heading) with no text yet, the cursor after its marker: where the text before the item
/// ends, and where the previous item's text starts (the new item's lines up with it).
pub fn empty_item(source: &Source, cursor: usize) -> Option<(usize, Option<usize>)> {
    let root = LinkedNode::new(source.root());
    let item = item_of(&root.leaf_at(cursor, Side::Before)?)?;
    if first_text(&item).is_some() {
        return None;
    }
    let mut before = item.prev_leaf();
    while let Some(node) = before.as_ref().filter(|n| n.kind() != SyntaxKind::Text) {
        before = node.prev_leaf();
    }
    let previous = item
        .prev_sibling()
        .filter(|sibling| sibling.kind() == item.kind());
    Some((before?.range().end, previous.as_ref().and_then(first_text)))
}

/// The heading or list item a marker (or the space after one) begins.
fn item_of<'a>(leaf: &LinkedNode<'a>) -> Option<LinkedNode<'a>> {
    // The space after a marker may follow the item rather than be in it.
    let marker = match leaf.kind() {
        SyntaxKind::Space => leaf.prev_leaf()?,
        _ => leaf.clone(),
    };
    if !is_marker(&marker) {
        return None;
    }
    let item = |node: &LinkedNode| {
        matches!(
            node.kind(),
            SyntaxKind::Heading
                | SyntaxKind::ListItem
                | SyntaxKind::EnumItem
                | SyntaxKind::TermItem
        )
    };
    std::iter::successors(marker.parent().cloned(), |n| n.parent().cloned())
        .take(2)
        .find(item)
}

/// The caret at the start of the line after the one `end` (the end of the text before the
/// break) is on.
pub fn below(document: &PagedDocument, end: Caret, kind: Break) -> Caret {
    let factor = match kind {
        Break::Line => LINE_PER_HEIGHT,
        Break::Paragraph => PARAGRAPH_PER_HEIGHT,
    };
    Caret {
        x: line_start(document, &end).unwrap_or(end.x),
        top: end.top + end.height * factor,
        ..end
    }
}

/// Where the line through a caret starts on its page: the leftmost text crossing its middle.
fn line_start(document: &PagedDocument, caret: &Caret) -> Option<f64> {
    let page = document.pages().get(caret.page)?;
    let mut start: Option<f64> = None;
    let middle = caret.top + caret.height / 2.0;
    leftmost(&page.frame, Transform::identity(), middle, &mut start);
    start
}

fn leftmost(frame: &Frame, transform: Transform, middle: f64, start: &mut Option<f64>) {
    for (pos, item) in frame.items() {
        match item {
            FrameItem::Group(group) => {
                let inner = transform
                    .pre_concat(Transform::translate(pos.x, pos.y))
                    .pre_concat(group.transform);
                leftmost(&group.frame, inner, middle, start);
            }
            FrameItem::Text(text) => {
                let metrics = text.font.metrics();
                let top = Point::new(pos.x, pos.y - metrics.ascender.at(text.size));
                let bottom = Point::new(pos.x, pos.y - metrics.descender.at(text.size));
                let (top, bottom) = (top.transform(transform), bottom.transform(transform));
                let (low, high) = (top.y.min(bottom.y).to_pt(), top.y.max(bottom.y).to_pt());
                if low <= middle && middle <= high {
                    let x = top.x.to_pt();
                    *start = Some(start.map_or(x, |s: f64| s.min(x)));
                }
            }
            _ => {}
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_empty_item_knows_the_text_before_it_and_the_previous_items_start() {
        let text = "- one\n- ";
        let source = Source::detached(text);
        assert_eq!(empty_item(&source, text.len()), Some((5, Some(2))));
        assert_eq!(empty_item(&source, text.len() - 1), Some((5, Some(2))));
        let after = Source::detached("Para\n\n+ ");
        assert_eq!(empty_item(&after, 8), Some((4, None)));
    }

    #[test]
    fn items_with_text_or_without_text_before_are_not_empty_items() {
        assert_eq!(empty_item(&Source::detached("- one\n- two"), 8), None);
        assert_eq!(empty_item(&Source::detached("- "), 2), None);
        assert_eq!(empty_item(&Source::detached("plain "), 6), None);
    }
}
