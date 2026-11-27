//! The link a cursor is in: what the preview's link card shows and edits while the cursor is
//! active on the pages.

use std::ops::Range;

use typst::syntax::{LinkedNode, Side, Source, SyntaxKind};

use crate::format::callee;

/// A link's bytes in its source.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Link {
    /// All of it: `#link(...)[...]`, or a bare URL.
    pub range: Range<usize>,
    /// Where it goes, as written: a string with its quotes, a label with its brackets, or the
    /// bare URL itself.
    pub target: Range<usize>,
    /// The text shown for it, inside its brackets, if it has any.
    pub body: Option<Range<usize>>,
}

/// The innermost link byte `cursor` is strictly inside.
pub fn link_at(source: &Source, cursor: usize) -> Option<Link> {
    let root = LinkedNode::new(source.root());
    [Side::Before, Side::After].into_iter().find_map(|side| {
        let mut node = root.leaf_at(cursor, side)?;
        loop {
            if let Some(link) = as_link(&node, source.text())
                && link.range.start < cursor
                && cursor < link.range.end
            {
                return Some(link);
            }
            node = node.parent()?.clone();
        }
    })
}

fn as_link(node: &LinkedNode, text: &str) -> Option<Link> {
    if node.kind() == SyntaxKind::Link {
        return Some(Link {
            range: node.range(),
            target: node.range(),
            body: None,
        });
    }
    if node.kind() != SyntaxKind::FuncCall || callee(node).as_deref() != Some("link") {
        return None;
    }
    let args = node.children().find(|c| c.kind() == SyntaxKind::Args)?;
    let target = args
        .children()
        .find(|c| matches!(c.kind(), SyntaxKind::Str | SyntaxKind::Label))?
        .range();
    let body = args
        .children()
        .find(|c| c.kind() == SyntaxKind::ContentBlock)
        .map(|block| block.range().start + 1..block.range().end - 1);
    let range = node.range();
    let start = if text[..range.start].ends_with('#') {
        range.start - 1
    } else {
        range.start
    };
    Some(Link {
        range: start..range.end,
        target,
        body,
    })
}
