//! Where a label points: the element it marks in the compiled document, for following a link or
//! reference to it. The place given is the start of the element's first text, so that the cursor
//! lands on what shows (a heading's title, a theorem's name) rather than on the code around it.

use std::collections::HashMap;

use typst::foundations::Label;
use typst::introspection::Introspector;
use typst::syntax::{LinkedNode, Source, SyntaxKind};
use typst::utils::PicoStr;
use typst_layout::PagedDocument;

use crate::paths;

/// The file (as a project path) and byte where the element labelled `name` starts showing, or
/// None when no element has that label.
pub fn label_place(
    document: &PagedDocument,
    sources: &HashMap<String, Source>,
    name: &str,
) -> Option<(String, usize)> {
    let label = Label::new(PicoStr::intern(name))?;
    let element = document.introspector().query_label(label).ok()?;
    let span = element.span();
    let path = paths::display(span.id()?);
    let source = sources.get(&path)?;
    let node = LinkedNode::new(source.root()).find(span)?;
    let start = first_text(&node).unwrap_or(node.range().start);
    Some((path, start))
}

/// Where the first text inside a node starts.
pub(crate) fn first_text(node: &LinkedNode) -> Option<usize> {
    if node.kind() == SyntaxKind::Text {
        return Some(node.range().start);
    }
    node.children().find_map(|child| first_text(&child))
}
