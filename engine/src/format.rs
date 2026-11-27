//! Word-processor formatting on Typst source: what styles are in effect at a place (for the
//! toolbar's buttons) and the edits that switch them on or off. Markup is used where Typst has
//! it (`*bold*`, `_italic_`, `` `code` ``, `$math$`), functions elsewhere (`#underline[…]`), and
//! the function form of bold and italic where markup would not work (inside a word, or across
//! paragraphs).

use std::ops::Range;

use typst::syntax::{LinkedNode, Side, SyntaxKind, SyntaxNode, ast};

pub use crate::format_blocks::block_edit;

/// What kind of text a place is in: formatting applies to markup only.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Mode {
    #[default]
    Markup,
    Math,
    Code,
    Raw,
}

/// The styles in effect at a place.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Styles {
    pub mode: Mode,
    pub bold: bool,
    pub italic: bool,
    pub underline: bool,
    pub strike: bool,
    pub highlight: bool,
    pub code: bool,
    pub superscript: bool,
    pub subscript: bool,
    pub math: bool,
    pub display_math: bool,
    pub link: bool,
    pub footnote: bool,
    pub quote: bool,
    /// The heading's level, or 0 outside headings.
    pub heading: usize,
    /// 1 in a bullet list item, 2 in a numbered one, 3 in a term list, else 0.
    pub list: u8,
}

/// A formatting command of the toolbar.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Command {
    Bold,
    Italic,
    Underline,
    Strike,
    Highlight,
    Code,
    Superscript,
    Subscript,
    Math,
    DisplayMath,
    Link,
    Footnote,
    Paragraph,
    Heading(u8),
    Bullet,
    Numbered,
    Quote,
}

/// An edit of the text: `range` is replaced by `text`, after which `selection` is selected (in
/// the new text). Byte offsets.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Edit {
    pub range: Range<usize>,
    pub text: String,
    pub selection: Range<usize>,
}

/// The function a call names, as in `#underline[…]`.
pub(crate) fn callee(node: &LinkedNode) -> Option<String> {
    let call = node.cast::<ast::FuncCall>()?;
    match call.callee() {
        ast::Expr::Ident(ident) => Some(ident.as_str().to_string()),
        _ => None,
    }
}

/// The node at a place and its ancestors, innermost first.
pub(crate) fn ancestors<'a>(root: &'a LinkedNode<'a>, cursor: usize) -> Vec<LinkedNode<'a>> {
    let Some(mut node) = root
        .leaf_at(cursor, Side::Before)
        .or_else(|| root.leaf_at(cursor, Side::After))
    else {
        return Vec::new();
    };
    let mut chain = vec![node.clone()];
    while let Some(parent) = node.parent() {
        node = parent.clone();
        chain.push(node.clone());
    }
    chain
}

/// As `ancestors`, but just after the closing delimiter of code, math or raw text embedded in
/// markup (`#h(1em)|`, `$x$|`, `` `raw`| ``), where typing goes on in markup: from that markup.
pub(crate) fn style_ancestors<'a>(root: &'a LinkedNode<'a>, cursor: usize) -> Vec<LinkedNode<'a>> {
    use SyntaxKind::*;
    let mut chain = ancestors(root, cursor);
    let closes = chain.first().is_some_and(|leaf| {
        leaf.range().end == cursor
            && matches!(
                leaf.kind(),
                RightParen | RightBracket | RightBrace | Dollar | RawDelim
            )
    });
    let embedded = chain.iter().position(|node| {
        node.range().end == cursor
            && node.parent_kind() == Some(Markup)
            && !markup_node(node.kind())
            && node.kind() != Markup
    });
    match embedded {
        Some(at) if closes => chain.split_off(at + 1),
        _ => chain,
    }
}

/// Leaves that are part of markup (text and its markers), as opposed to code in it.
fn markup_leaf(kind: SyntaxKind) -> bool {
    use SyntaxKind::*;
    matches!(
        kind,
        Text | Space
            | Linebreak
            | Parbreak
            | Escape
            | Shorthand
            | SmartQuote
            | Star
            | Underscore
            | HeadingMarker
            | ListMarker
            | EnumMarker
            | TermMarker
            | Colon
            | LeftBracket
            | RightBracket
            | Link
            | Ref
            | RefMarker
            | Label
            | Markup
    )
}

/// The styles at byte `cursor` of `text`.
pub fn styles_at(text: &str, cursor: usize) -> Styles {
    let tree = typst::syntax::parse(text);
    let root = LinkedNode::new(&tree);
    let chain = style_ancestors(&root, cursor.min(text.len()));
    let mut styles = Styles {
        mode: mode_of(&chain),
        ..Styles::default()
    };
    for node in &chain {
        apply_node(node, &mut styles);
    }
    styles
}

pub(crate) fn mode_of(chain: &[LinkedNode]) -> Mode {
    let Some(leaf) = chain.first() else {
        return Mode::Markup;
    };
    // Markup when every node up to the nearest markup is part of markup; any code construct on
    // the way (a call, its arguments, a let) makes it code, even its spaces.
    for node in chain {
        match node.kind() {
            SyntaxKind::Raw => return Mode::Raw,
            SyntaxKind::Equation | SyntaxKind::Math => return Mode::Math,
            // Just inside a content block's `[`: its markup.
            SyntaxKind::ContentBlock if leaf.kind() == SyntaxKind::LeftBracket => {
                return Mode::Markup;
            }
            SyntaxKind::Markup => {
                return if markup_leaf(leaf.kind()) {
                    Mode::Markup
                } else {
                    Mode::Code
                };
            }
            kind if node.range() != leaf.range() && !markup_node(kind) => return Mode::Code,
            _ => {}
        }
    }
    Mode::Markup
}

/// Nodes of markup that contain other markup.
fn markup_node(kind: SyntaxKind) -> bool {
    use SyntaxKind::*;
    matches!(
        kind,
        Strong | Emph | Heading | ListItem | EnumItem | TermItem | Link | Ref | ContentBlock
    )
}

fn apply_node(node: &LinkedNode, styles: &mut Styles) {
    match node.kind() {
        SyntaxKind::Strong => styles.bold = true,
        SyntaxKind::Emph => styles.italic = true,
        SyntaxKind::Raw => styles.code = true,
        SyntaxKind::Equation => {
            let block = node.cast::<ast::Equation>().is_some_and(|e| e.block());
            styles.math = !block;
            styles.display_math = block;
        }
        SyntaxKind::Heading if styles.heading == 0 => {
            styles.heading = node.cast::<ast::Heading>().map_or(1, |h| h.depth().get());
        }
        SyntaxKind::ListItem if styles.list == 0 => styles.list = 1,
        SyntaxKind::EnumItem if styles.list == 0 => styles.list = 2,
        SyntaxKind::TermItem if styles.list == 0 => styles.list = 3,
        SyntaxKind::FuncCall => match callee(node).as_deref() {
            Some("strong") => styles.bold = true,
            Some("emph") => styles.italic = true,
            Some("underline") => styles.underline = true,
            Some("strike") => styles.strike = true,
            Some("highlight") => styles.highlight = true,
            Some("super") => styles.superscript = true,
            Some("sub") => styles.subscript = true,
            Some("link") => styles.link = true,
            Some("footnote") => styles.footnote = true,
            Some("quote") => styles.quote = true,
            _ => {}
        },
        _ => {}
    }
}

/// The edit a command makes on `text` with `selection` selected (byte offsets), or None when it
/// does not apply there (in code, or text the command cannot wrap).
pub fn apply(text: &str, selection: Range<usize>, command: Command) -> Option<Edit> {
    let selection = selection.start.min(text.len())..selection.end.min(text.len());
    match command {
        Command::Paragraph
        | Command::Heading(_)
        | Command::Bullet
        | Command::Numbered
        | Command::Quote => block_edit(text, selection, command),
        _ => crate::format_inline::inline_edit(text, selection, command),
    }
}

/// Parses text; a helper for the editing modules.
pub(crate) fn parse(text: &str) -> SyntaxNode {
    typst::syntax::parse(text)
}
