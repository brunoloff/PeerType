//! The equation a cursor is in: what the preview's source lens shows and edits while the cursor
//! is active on the pages.

use std::ops::Range;

use typst::syntax::{LinkedNode, Side, Source, SyntaxKind, ast};

/// An equation's bytes in its source, from its opening `$` to after its closing one.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Equation {
    pub range: Range<usize>,
    /// Display math (on a line of its own) rather than inline.
    pub block: bool,
}

/// The innermost equation byte `cursor` is strictly inside (between its dollar signs).
pub fn equation_at(source: &Source, cursor: usize) -> Option<Equation> {
    let root = LinkedNode::new(source.root());
    [Side::Before, Side::After].into_iter().find_map(|side| {
        let mut node = root.leaf_at(cursor, side)?;
        loop {
            let range = node.range();
            if node.kind() == SyntaxKind::Equation && range.start < cursor && cursor < range.end {
                let block = node.cast::<ast::Equation>()?.block();
                return Some(Equation { range, block });
            }
            node = node.parent()?.clone();
        }
    })
}
