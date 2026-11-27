//! Compiling again after edits at every kind of place, from the last compile's answers (CP-09),
//! gives Typst's own pages and the same carets as a compile from scratch.

mod common;

use common::{CHAPTER, RICH, at};
use peertype_typst::caret::carets;
use peertype_typst::compile::compile;
use peertype_typst::paths::project_file;
use peertype_typst::world::{Options, Project};
use typst::World;
use typst::utils::hash128;
use typst_layout::PagedDocument;

fn project() -> Project {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), RICH);
    project
        .files
        .set_text(project_file("chapter.typ").unwrap(), CHAPTER);
    project
}

fn pages(document: &PagedDocument) -> Vec<u128> {
    document.pages().iter().map(hash128).collect()
}

/// (file, place, bytes replaced there, the new text): edits of every kind of place.
const EDITS: &[(&str, &str, usize, &str)] = &[
    ("main.typ", "Plain", 0, "Longer text that wraps the line. "),
    ("main.typ", "Intro <", 5, " and more"),
    ("main.typ", "intro>\n", 1, "x"),
    ("main.typ", "xntro>\n", 1, "i"),
    ("main.typ", "@pic", 1, "intro"),
    ("main.typ", "k$ math", 0, "k^2"),
    ("main.typ", "mat(1", 4, "1, 0; "),
    ("main.typ", "12cm", 2, "8"),
    ("main.typ", "[Ada]", 1, "Grace"),
    ("main.typ", "- second", 0, "- new item\n"),
    ("main.typ", "Final", 0, "#pagebreak()\n"),
    ("chapter.typ", "Included", 0, "= New heading\n"),
    ("chapter.typ", "here.", 5, " ü😀 More words."),
];

/// The main file's places whose carets are compared after each edit.
const PLACES: &[&str] = &["Plain", "words*", "first", "back]", "math.", "Box", "Final"];

#[test]
fn edits_anywhere_give_typsts_own_pages_and_carets() {
    let mut project = project();
    compile(&mut project).unwrap();
    for (path, place, len, text) in EDITS {
        let id = project_file(path).unwrap();
        let now = project.source(id).unwrap().text().to_string();
        let byte = at(&now, place);
        let start = project.utf16_position(id, byte).unwrap();
        let end = project.utf16_position(id, byte + len).unwrap();
        project.files.edit(id, start, end, text).unwrap();
        let compiled = compile(&mut project).unwrap();
        let what = format!("after {text:?} at {place:?} in {path}");
        let own = typst::compile::<PagedDocument>(&project).output;
        let (seeded, own) = match (compiled.document, own) {
            (Some(seeded), Ok(own)) => (seeded, own),
            // A label renamed away breaks its references: the same errors as Typst's.
            (None, Err(errors)) => {
                let messages: Vec<String> = errors.iter().map(|e| e.message.to_string()).collect();
                let ours: Vec<String> = compiled
                    .diagnostics
                    .iter()
                    .map(|d| d.message.clone())
                    .collect();
                assert_eq!(ours, messages, "{what}");
                continue;
            }
            (_, own) => panic!("{what}: {:?} {:?}", compiled.diagnostics, own.err()),
        };
        assert_eq!(pages(&seeded), pages(&own), "{what}");
        let main = &compiled.sources["main.typ"];
        for place in PLACES {
            let cursor = at(main.text(), place);
            let found = carets(&seeded, main, cursor);
            assert_eq!(found, carets(&own, main, cursor), "{what}: at {place:?}");
            assert!(
                found.iter().all(|c| c.exact),
                "{what}: at {place:?}: {found:?}"
            );
        }
    }
}

#[test]
fn a_broken_reference_and_its_fix_compile_as_typst_does() {
    let mut project = project();
    compile(&mut project).unwrap();
    let main = project_file("main.typ").unwrap();
    let broken = RICH.replace("@pic", "@nothing");
    project.files.set_text(main, &broken);
    let failed = compile(&mut project).unwrap();
    assert!(failed.document.is_none());
    assert!(
        failed
            .diagnostics
            .iter()
            .any(|d| d.is_error && d.path == "main.typ")
    );
    project.files.set_text(main, RICH);
    let fixed = compile(&mut project).unwrap();
    let own = typst::compile::<PagedDocument>(&project).output.unwrap();
    assert_eq!(pages(&fixed.document.unwrap()), pages(&own));
}
