//! Syntax highlighting: Typst's tags for ranges of a text, in UTF-16.

use typst::syntax::{LinkedNode, Tag, highlight, parse};

/// A highlighted UTF-16 range.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Highlight {
    pub start: usize,
    pub end: usize,
    pub tag: Tag,
}

/// Parses a text and tags its leaves, in order and without overlaps.
///
/// Typst tags some inner nodes rather than leaves (a heading, strong text): a leaf without a
/// tag of its own takes the innermost tag around it, as in Typst's HTML highlighting.
pub fn highlights(text: &str) -> Vec<Highlight> {
    let root = parse(text);
    let mut out = Vec::new();
    let mut position = 0;
    walk(&LinkedNode::new(&root), None, &mut position, &mut out);
    out
}

/// Visits a node's leaves; `position` is the UTF-16 offset of the next leaf.
fn walk(node: &LinkedNode, inherited: Option<Tag>, position: &mut usize, out: &mut Vec<Highlight>) {
    let tag = highlight(node).or(inherited);
    if node.get().children().len() == 0 {
        let start = *position;
        *position += node.leaf_text().encode_utf16().count();
        if let Some(tag) = tag
            && *position > start
        {
            out.push(Highlight {
                start,
                end: *position,
                tag,
            });
        }
        return;
    }
    for child in node.children() {
        walk(&child, tag, position, out);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tags_headings_and_comments_in_utf16() {
        let found = highlights("// ü\n= Ä");
        assert_eq!(
            found[0],
            Highlight {
                start: 0,
                end: 4,
                tag: Tag::Comment
            }
        );
        assert!(found.iter().any(|h| h.tag == Tag::Heading && h.end == 8));
    }

    #[test]
    fn plain_text_has_no_highlights() {
        assert!(highlights("just words").is_empty());
        assert!(highlights("").is_empty());
    }
}
