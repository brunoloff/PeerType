//! Inline formatting: wrapping a selection in a style, or taking a style off again.

use std::ops::Range;

use typst::syntax::{LinkedNode, SyntaxKind};

use crate::format::{Command, Edit, Mode, callee, parse, style_ancestors, styles_at};

/// How a style is written: as markup (opening, closing, the node it parses to) and as a
/// function call.
struct Style {
    markup: Option<(&'static str, &'static str, SyntaxKind)>,
    function: Option<&'static str>,
    /// With nothing selected, whether the word at the cursor is what gets styled.
    word: bool,
}

fn style(command: Command) -> Option<Style> {
    let markup = |open, close, kind| Some((open, close, kind));
    let (markup, function, word) = match command {
        Command::Bold => (markup("*", "*", SyntaxKind::Strong), Some("strong"), true),
        Command::Italic => (markup("_", "_", SyntaxKind::Emph), Some("emph"), true),
        Command::Code => (markup("`", "`", SyntaxKind::Raw), None, true),
        Command::Math => (markup("$", "$", SyntaxKind::Equation), None, false),
        Command::DisplayMath => (markup("$ ", " $", SyntaxKind::Equation), None, false),
        Command::Underline => (None, Some("underline"), true),
        Command::Strike => (None, Some("strike"), true),
        Command::Highlight => (None, Some("highlight"), true),
        Command::Superscript => (None, Some("super"), true),
        Command::Subscript => (None, Some("sub"), true),
        Command::Footnote => (None, Some("footnote"), false),
        Command::Link => (None, Some("link"), true),
        _ => return None,
    };
    Some(Style {
        markup,
        function,
        word,
    })
}

/// Switches an inline style at the selection: off when the selection is in it, else on.
pub fn inline_edit(text: &str, selection: Range<usize>, command: Command) -> Option<Edit> {
    let style = style(command)?;
    let tree = parse(text);
    let root = LinkedNode::new(&tree);
    if let Some((outer, inner)) = enclosing(&root, text, selection.start, command, &style) {
        return Some(unwrap(text, outer, inner, selection));
    }
    if styles_at(text, selection.start).mode != Mode::Markup {
        return None;
    }
    Some(wrap(text, selection, command, &style))
}

/// The node of this style around a place: its whole range and its content's.
fn enclosing(
    root: &LinkedNode,
    text: &str,
    at: usize,
    command: Command,
    style: &Style,
) -> Option<(Range<usize>, Range<usize>)> {
    for node in style_ancestors(root, at) {
        let range = node.range();
        if let Some((open, close, kind)) = style.markup
            && node.kind() == kind
            && fits(text, &range, command)
        {
            let inner = range.start + open.len()..range.end.saturating_sub(close.len());
            let inner = if command == Command::DisplayMath {
                trimmed(text, inner)
            } else {
                inner
            };
            return Some((range, inner));
        }
        if node.kind() == SyntaxKind::FuncCall
            && style.function.is_some()
            && callee(&node).as_deref() == style.function
        {
            let body = node
                .children()
                .find(|c| c.kind() == SyntaxKind::Args)
                .and_then(|args| {
                    args.children()
                        .find(|c| c.kind() == SyntaxKind::ContentBlock)
                })?;
            let body = body.range();
            let start = if text[..range.start].ends_with('#') {
                range.start - 1
            } else {
                range.start
            };
            return Some((start..range.end, body.start + 1..body.end - 1));
        }
    }
    None
}

/// Whether a node of the markup's kind is this command's: inline or display math, inline raw.
fn fits(text: &str, range: &Range<usize>, command: Command) -> bool {
    let node = &text[range.clone()];
    match command {
        Command::Math => !(node.starts_with("$ ") || node.starts_with("$\n")),
        Command::DisplayMath => node.starts_with("$ ") || node.starts_with("$\n"),
        Command::Code => !node.starts_with("```"),
        _ => true,
    }
}

fn trimmed(text: &str, range: Range<usize>) -> Range<usize> {
    let part = &text[range.clone()];
    let start = range.start + (part.len() - part.trim_start().len());
    let end = range.end - (part.len() - part.trim_end().len());
    start..end.max(start)
}

/// The style taken off: its content stays, and the selection with it.
fn unwrap(text: &str, outer: Range<usize>, inner: Range<usize>, selection: Range<usize>) -> Edit {
    let content = text[inner.clone()].to_string();
    let shift = |at: usize| outer.start + at.saturating_sub(inner.start).min(content.len());
    let selection = shift(selection.start)..shift(selection.end);
    Edit {
        range: outer,
        selection,
        text: content,
    }
}

fn wraps_word(c: Option<char>) -> bool {
    c.is_some_and(char::is_alphanumeric)
}

/// The style put on: around the selection (less its outer spaces), or the word at the cursor,
/// or an empty pair with the cursor inside.
fn wrap(text: &str, selection: Range<usize>, command: Command, style: &Style) -> Edit {
    let (mut start, mut end) = (selection.start, selection.end);
    if start == end && style.word {
        while wraps_word(text[..start].chars().next_back()) {
            start -= text[..start].chars().next_back().map_or(1, char::len_utf8);
        }
        while wraps_word(text[end..].chars().next()) {
            end += text[end..].chars().next().map_or(1, char::len_utf8);
        }
    }
    if start < end {
        let part = &text[start..end];
        start += part.len() - part.trim_start().len();
        end -= part.len() - part.trim_end().len();
        end = end.max(start);
    }
    let content = &text[start..end];
    if command == Command::Link {
        return link(start..end, content);
    }
    let inside_word =
        wraps_word(text[..start].chars().next_back()) || wraps_word(text[end..].chars().next());
    let (open, close) = match (style.markup, style.function) {
        (Some((open, close, _)), function)
            if function.is_none() || (!inside_word && !content.contains("\n\n")) =>
        {
            (open.to_string(), close.to_string())
        }
        (_, Some(function)) => (format!("#{function}["), "]".to_string()),
        _ => (String::new(), String::new()),
    };
    let cursor = start + open.len();
    Edit {
        range: start..end,
        text: format!("{open}{content}{close}"),
        selection: cursor..cursor + content.len(),
    }
}

/// A link: around text, with the address selected to type; a selected address links itself.
fn link(range: Range<usize>, content: &str) -> Edit {
    let address = content.starts_with("http://")
        || content.starts_with("https://")
        || content.starts_with("www.");
    if address && !content.contains(char::is_whitespace) {
        let text = format!("#link(\"{content}\")");
        let end = range.start + text.len();
        return Edit {
            range,
            text,
            selection: end..end,
        };
    }
    let open = "#link(\"";
    let placeholder = "https://";
    let text = format!("{open}{placeholder}\")[{content}]");
    let at = range.start + open.len();
    Edit {
        range,
        text,
        selection: at..at + placeholder.len(),
    }
}
