//! Function calls and set rules as written: their names, arguments and where each part is, for
//! the preview's cards that edit them (the call inspector, the table strip, the style panel).

use std::ops::Range;

use typst::syntax::{LinkedNode, Source, SyntaxKind};

/// How deep the calls inside arguments are read (a table's cells, a figure's image).
const NESTING: usize = 4;

/// One argument of a call.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Arg {
    /// `name` of a named argument; none for a positional one.
    pub name: Option<String>,
    /// All of it, the name too.
    pub range: Range<usize>,
    /// Its value.
    pub value: Range<usize>,
    /// The value's syntax kind, as Typst names it ("numeric", "string", "content block", ...).
    pub kind: &'static str,
    /// The call the value is, if it is one.
    pub call: Option<Box<Call>>,
}

/// A call (`#block(width: 50%)[...]`) or a set rule (`#set text(size: 11pt)`).
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Call {
    /// The function as written: "block", "table.cell".
    pub name: String,
    /// All of it, with the `#` before it in markup.
    pub range: Range<usize>,
    /// The function's name in it.
    pub callee: Range<usize>,
    /// From the opening parenthesis to after the closing one, if it has them.
    pub parens: Option<Range<usize>>,
    /// All its arguments, the trailing content blocks too.
    pub args: Range<usize>,
    pub items: Vec<Arg>,
    /// A set rule rather than a call.
    pub set: bool,
}

/// The call or set rule a node is, if it is one.
pub fn as_call(node: &LinkedNode, text: &str) -> Option<Call> {
    as_call_at(node, text, NESTING)
}

fn as_call_at(node: &LinkedNode, text: &str, depth: usize) -> Option<Call> {
    let set = match node.kind() {
        SyntaxKind::FuncCall => false,
        SyntaxKind::SetRule => true,
        _ => return None,
    };
    let args_node = node.children().find(|c| c.kind() == SyntaxKind::Args)?;
    let callee = node
        .children()
        .find(|c| !c.kind().is_trivia() && c.kind() != SyntaxKind::Set)?
        .range();
    let parens = parens_of(&args_node);
    let items = if depth == 0 {
        Vec::new()
    } else {
        items_of(&args_node, text, depth - 1)
    };
    Some(Call {
        name: text[callee.clone()].to_string(),
        range: with_hash(node.range(), text),
        callee,
        parens,
        args: args_node.range(),
        items,
        set,
    })
}

/// A range with the `#` before it, if there is one.
pub fn with_hash(range: Range<usize>, text: &str) -> Range<usize> {
    if text[..range.start].ends_with('#') {
        range.start - 1..range.end
    } else {
        range
    }
}

fn parens_of(args: &LinkedNode) -> Option<Range<usize>> {
    let open = args
        .children()
        .find(|c| c.kind() == SyntaxKind::LeftParen)?;
    let close = args
        .children()
        .find(|c| c.kind() == SyntaxKind::RightParen)?;
    Some(open.range().start..close.range().end)
}

fn items_of(args: &LinkedNode, text: &str, depth: usize) -> Vec<Arg> {
    args.children()
        .filter_map(|child| match child.kind() {
            SyntaxKind::Named => named(&child, text, depth),
            SyntaxKind::Spread => None,
            kind if kind.is_trivia() || punctuation(kind) => None,
            _ => Some(arg(None, child.range(), &child, text, depth)),
        })
        .collect()
}

fn punctuation(kind: SyntaxKind) -> bool {
    matches!(
        kind,
        SyntaxKind::LeftParen | SyntaxKind::RightParen | SyntaxKind::Comma | SyntaxKind::Colon
    )
}

fn named(node: &LinkedNode, text: &str, depth: usize) -> Option<Arg> {
    let name = node.children().find(|c| c.kind() == SyntaxKind::Ident)?;
    let value = node
        .children()
        .skip_while(|c| c.kind() != SyntaxKind::Colon)
        .skip(1)
        .find(|c| !c.kind().is_trivia())?;
    let name = text[name.range()].to_string();
    Some(arg(Some(name), node.range(), &value, text, depth))
}

fn arg(
    name: Option<String>,
    range: Range<usize>,
    value: &LinkedNode,
    text: &str,
    depth: usize,
) -> Arg {
    Arg {
        name,
        range,
        value: value.range(),
        kind: value.kind().name(),
        call: as_call_at(value, text, depth).map(Box::new),
    }
}

/// The calls and set rules around a byte, innermost first: those it is strictly inside.
pub fn calls_at(source: &Source, cursor: usize) -> Vec<Call> {
    let root = LinkedNode::new(source.root());
    let text = source.text();
    let Some(mut node) = root
        .leaf_at(cursor, typst::syntax::Side::After)
        .or_else(|| root.leaf_at(cursor, typst::syntax::Side::Before))
    else {
        return Vec::new();
    };
    let mut found = Vec::new();
    loop {
        if let Some(call) = as_call(&node, text)
            && call.range.start < cursor
            && cursor < call.range.end
        {
            found.push(call);
        }
        let Some(parent) = node.parent() else {
            return found;
        };
        node = parent.clone();
    }
}

/// Calls that draw nothing themselves (spacing and breaks), written in markup: where the pages
/// show a marker for each so that the cursor can get to them.
pub fn spacers(source: &Source) -> Vec<Call> {
    const SPACERS: [&str; 4] = ["v", "h", "pagebreak", "colbreak"];
    let mut found = Vec::new();
    walk(&LinkedNode::new(source.root()), &mut |node| {
        let in_markup = node.parent_kind() == Some(SyntaxKind::Markup);
        if in_markup
            && let Some(call) = as_call(node, source.text())
            && !call.set
            && SPACERS.contains(&call.name.as_str())
        {
            found.push(call);
        }
    });
    found
}

/// Every set rule of a text, in order: the document's style.
pub fn set_rules(source: &Source) -> Vec<Call> {
    let mut found = Vec::new();
    walk(&LinkedNode::new(source.root()), &mut |node| {
        if node.kind() == SyntaxKind::SetRule
            && let Some(call) = as_call(node, source.text())
        {
            found.push(call);
        }
    });
    found
}

fn walk(node: &LinkedNode, f: &mut impl FnMut(&LinkedNode)) {
    f(node);
    for child in node.children() {
        walk(&child, f);
    }
}
