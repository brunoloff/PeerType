//! Helpers shared by the position tests: compiled fixture projects and positions in them.
//!
//! Each test binary uses part of these, so the unused rest is allowed there.
#![allow(dead_code)]

use std::collections::HashMap;

use peertype_typst::caret::{Caret, carets};
use peertype_typst::compile::compile;
use peertype_typst::glyphs::{Indexes, Sources};
use peertype_typst::hit::{Hit, position_at};
use peertype_typst::paths::project_file;
use peertype_typst::selection::{Area, selection};
use peertype_typst::world::{Options, Project};
use typst::syntax::{LinkedNode, Source, Span, SyntaxKind};
use typst_layout::PagedDocument;

/// The main file of the rich fixture: every kind of markup, code, math, links, labels,
/// references, a figure and an included file, on small pages so that it spans several.
pub const RICH: &str = "#set page(width: 12cm, height: 8cm, margin: 1cm)
#set heading(numbering: \"1.\")
#let name = [Ada]
= Intro <intro>
Plain text with *strong words*, _emph words_ and `raw code` here.
A line with ünïcödé — and 😀 emoji.

- first item
- second *item*
+ numbered one

See #link(\"https://typst.app\")[the docs], #link(<intro>)[back] and https://example.org now.
Refer to @intro and @pic. Hello #name again. #h(1em) After space.

Inline $a/b + sum_(k=1)^n k$ math.
$ lim_(x -> 0) (sin x)/x = mat(1, 2; 3, 4) $ <eq>

#figure(rect[Box], caption: [A caption]) <pic>
#include \"chapter.typ\"
Final words.
";

/// The file RICH includes.
pub const CHAPTER: &str = "== Chapter\nIncluded text here.\n";

/// A compiled project: its pages and its sources as compiled, by path.
pub struct Doc {
    pub document: PagedDocument,
    pub sources: HashMap<String, Source>,
    pub indexes: Indexes,
}

/// Compiles files given as (path, text); the first is the main file.
pub fn compile_files(files: &[(&str, &str)]) -> Doc {
    let mut project = Project::new(&Options::default());
    for (path, text) in files {
        project.files.set_text(project_file(path).unwrap(), text);
    }
    project.set_main(project_file(files[0].0).unwrap());
    let compiled = compile(&mut project).expect("the main file exists");
    let document = compiled
        .document
        .unwrap_or_else(|| panic!("compiling fails: {:?}", compiled.diagnostics));
    Doc {
        document,
        sources: compiled.sources,
        indexes: Indexes::default(),
    }
}

/// Compiles a lone main file.
pub fn compile_main(main: &str) -> Doc {
    compile_files(&[("main.typ", main)])
}

/// The rich fixture, with its included chapter.
pub fn rich() -> Doc {
    compile_files(&[("main.typ", RICH), ("chapter.typ", CHAPTER)])
}

impl Doc {
    pub fn source(&self, path: &str) -> &Source {
        &self.sources[path]
    }

    pub fn carets(&self, path: &str, byte: usize) -> Vec<Caret> {
        carets(&self.document, self.source(path), byte)
    }

    /// The only caret of a place, failing loudly when there is not exactly one.
    pub fn one(&self, path: &str, byte: usize) -> Caret {
        let found = self.carets(path, byte);
        assert_eq!(found.len(), 1, "{path}@{byte}: {found:?}");
        found[0]
    }

    pub fn selection(&self, path: &str, range: std::ops::Range<usize>) -> Vec<Area> {
        selection(&self.document, self.source(path), range)
    }

    /// The source position under a point on a page.
    pub fn hit(&self, page: usize, x: f64, y: f64) -> Option<Hit> {
        let mut sources = Sources::new(self.sources.values());
        position_at(&self.document, &mut sources, page, x, y)
    }

    /// The pages a node's glyphs show on.
    pub fn pages_of(&self, span: Span) -> Vec<usize> {
        self.indexes.pages(&self.document).of([span])
    }

    pub fn path_of(&self, hit: &Hit) -> String {
        peertype_typst::paths::display(hit.file)
    }
}

/// The byte where `needle` starts in `text`, failing loudly when it is missing.
pub fn at(text: &str, needle: &str) -> usize {
    text.find(needle)
        .unwrap_or_else(|| panic!("{needle:?} is not in the text"))
}

/// Every character boundary of a text, its end too.
pub fn boundaries(text: &str) -> Vec<usize> {
    let mut all: Vec<usize> = text.char_indices().map(|(i, _)| i).collect();
    all.push(text.len());
    all
}

/// A text leaf of markup or math: its span and bytes.
#[derive(Debug, Clone)]
pub struct TextLeaf {
    pub span: Span,
    pub range: std::ops::Range<usize>,
    pub math: bool,
}

/// Every text leaf of a source, in order.
pub fn text_leaves(source: &Source) -> Vec<TextLeaf> {
    let mut out = Vec::new();
    collect(&LinkedNode::new(source.root()), &mut out);
    out
}

fn collect(node: &LinkedNode, out: &mut Vec<TextLeaf>) {
    let kind = node.kind();
    if matches!(kind, SyntaxKind::Text | SyntaxKind::MathText) {
        out.push(TextLeaf {
            span: node.span(),
            range: node.range(),
            math: kind == SyntaxKind::MathText,
        });
    }
    for child in node.children() {
        collect(&child, out);
    }
}

/// The character boundaries inside a range of a text, both ends too.
pub fn boundaries_in(text: &str, range: &std::ops::Range<usize>) -> Vec<usize> {
    boundaries(&text[range.clone()])
        .into_iter()
        .map(|i| range.start + i)
        .collect()
}

/// Whether two carets stand at the same place.
pub fn same_place(a: &Caret, b: &Caret) -> bool {
    a.page == b.page && (a.x - b.x).abs() < 0.01 && (a.top - b.top).abs() < 0.01
}
