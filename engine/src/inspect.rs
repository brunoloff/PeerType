//! What a cursor is in, for the preview's cards: the calls around it, a reference or citation,
//! the heading, figure or equation it is in (and its label), and code that makes the text.

use std::ops::Range;

use typst::syntax::{LinkedNode, Source, SyntaxKind, ast};

use crate::calls::{self, Call, with_hash};
use crate::format::{self, Mode};

/// `@name`, `#ref(<name>)` or `#cite(<name>)`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Reference {
    /// All of it.
    pub range: Range<usize>,
    /// The label's name, without `@` or `<>`.
    pub name: String,
    pub name_range: Range<usize>,
    /// The supplement: inside its brackets for `@name[...]`, the argument's value for a call.
    pub supplement: Option<Range<usize>>,
    /// "at" for `@name` (a reference or a citation), "ref" or "cite" for the calls.
    pub form: &'static str,
}

/// A heading, figure or equation, which a label can name.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Labelled {
    /// "heading", "figure" or "equation".
    pub kind: &'static str,
    pub range: Range<usize>,
    /// Its label, `<name>` with the brackets, and the name.
    pub label: Option<(Range<usize>, String)>,
    /// Where a new label goes (a space and the label).
    pub insert: usize,
}

/// Code that makes the text at the cursor rather than the text being written there.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Generated {
    /// "let", "for", "while", "context", "show" or "function".
    pub kind: &'static str,
    pub range: Range<usize>,
    /// What it names or applies to: the variable, the show rule's selector.
    pub name: Option<String>,
}

/// Everything about a cursor's place.
#[derive(Debug, Clone, PartialEq)]
pub struct Inspection {
    /// The syntax kind of the leaf at the cursor, as Typst names it.
    pub leaf: &'static str,
    pub mode: Mode,
    /// Calls and set rules around the cursor, innermost first.
    pub calls: Vec<Call>,
    pub reference: Option<Reference>,
    pub labelled: Option<Labelled>,
    pub generated: Option<Generated>,
}

/// What the cursor at a byte is in.
pub fn inspect(source: &Source, cursor: usize) -> Inspection {
    let root = LinkedNode::new(source.root());
    let chain = format::ancestors(&root, cursor);
    let text = source.text();
    let inside = |node: &LinkedNode| node.range().start < cursor && cursor <= node.range().end;
    Inspection {
        leaf: chain.first().map_or("markup", |leaf| leaf.kind().name()),
        mode: format::mode_of(&chain),
        calls: calls::calls_at(source, cursor),
        reference: chain
            .iter()
            .filter(|n| inside(n))
            .find_map(|n| reference(n, text)),
        labelled: chain.iter().find_map(|n| labelled(n, text)),
        generated: chain
            .iter()
            .filter(|n| inside(n))
            .find_map(|n| generated(n, text)),
    }
}

fn reference(node: &LinkedNode, text: &str) -> Option<Reference> {
    if node.kind() == SyntaxKind::Ref {
        let marker = node
            .children()
            .find(|c| c.kind() == SyntaxKind::RefMarker)?;
        let name_range = marker.range().start + 1..marker.range().end;
        let supplement = node
            .children()
            .find(|c| c.kind() == SyntaxKind::ContentBlock)
            .map(|block| block.range().start + 1..block.range().end - 1);
        return Some(Reference {
            range: node.range(),
            name: text[name_range.clone()].to_string(),
            name_range,
            supplement,
            form: "at",
        });
    }
    let call = calls::as_call(node, text)?;
    let form = match call.name.as_str() {
        "ref" => "ref",
        "cite" => "cite",
        _ => return None,
    };
    let label = call
        .items
        .iter()
        .find(|a| a.name.is_none() && a.kind == "label")?;
    let name_range = label.value.start + 1..label.value.end - 1;
    Some(Reference {
        range: call.range.clone(),
        name: text[name_range.clone()].to_string(),
        name_range,
        supplement: call
            .items
            .iter()
            .find(|a| a.name.as_deref() == Some("supplement"))
            .map(|a| a.value.clone()),
        form,
    })
}

fn labelled(node: &LinkedNode, text: &str) -> Option<Labelled> {
    let kind = match node.kind() {
        SyntaxKind::Heading => "heading",
        SyntaxKind::Equation => "equation",
        SyntaxKind::FuncCall if format::callee(node).as_deref() == Some("figure") => "figure",
        _ => return None,
    };
    let range = with_hash(node.range(), text);
    let label = heading_label(node).or_else(|| label_after(node));
    let insert = match (&label, kind) {
        (Some((at, _)), _) => at.end,
        (None, "heading") => trimmed_end(node, text),
        (None, _) => range.end,
    };
    Some(Labelled {
        kind,
        range,
        label,
        insert,
    })
}

/// A heading's label may be the last thing in its text.
fn heading_label(node: &LinkedNode) -> Option<(Range<usize>, String)> {
    let body = node.children().find(|c| c.kind() == SyntaxKind::Markup)?;
    let last = body.children().rev().find(|c| !c.kind().is_trivia())?;
    let label = last.cast::<ast::Label>()?;
    Some((last.range(), label.get().to_string()))
}

/// Where a heading's text ends, before any spaces at its end.
fn trimmed_end(node: &LinkedNode, text: &str) -> usize {
    let range = node.range();
    range.start + text[range].trim_end().len()
}

/// The label right after a node, past spaces.
fn label_after(node: &LinkedNode) -> Option<(Range<usize>, String)> {
    let next = node.next_sibling()?;
    let label = next.cast::<ast::Label>()?;
    Some((next.range(), label.get().to_string()))
}

fn generated(node: &LinkedNode, text: &str) -> Option<Generated> {
    let (kind, name) = match node.kind() {
        SyntaxKind::LetBinding => {
            let binding = node.cast::<ast::LetBinding>()?;
            let name = binding
                .kind()
                .bindings()
                .first()
                .map(|i| i.as_str().to_string());
            ("let", name)
        }
        SyntaxKind::ForLoop => ("for", None),
        SyntaxKind::WhileLoop => ("while", None),
        SyntaxKind::Contextual => ("context", None),
        SyntaxKind::ShowRule => {
            let selector = node
                .children()
                .skip_while(|c| c.kind() != SyntaxKind::Show)
                .skip(1)
                .find(|c| !c.kind().is_trivia())
                .filter(|c| c.kind() != SyntaxKind::Colon)
                .map(|c| text[c.range()].to_string());
            ("show", selector)
        }
        SyntaxKind::Closure => ("function", None),
        _ => return None,
    };
    Some(Generated {
        kind,
        range: with_hash(node.range(), text),
        name,
    })
}
