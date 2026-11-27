//! Compiling again after an edit from the last compile's answers gives Typst's own result.

use peertype_typst::compile::compile;
use peertype_typst::paths::project_file;
use peertype_typst::relayout::compile_from;
use peertype_typst::world::{Options, Project};
use typst::World;
use typst::utils::hash128;
use typst_layout::PagedDocument;

fn project(main: &str) -> Project {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    project
}

/// The pages' hashes: equal for equal pages of the same sources.
fn pages(document: &PagedDocument) -> Vec<u128> {
    document.pages().iter().map(hash128).collect()
}

/// Sections on pages of their own, each referring to the next one and to its page.
fn references() -> String {
    let mut text = String::from("#set heading(numbering: \"1.\")\n#outline()\n");
    for i in 0..6 {
        text.push_str(&format!(
            "#pagebreak()\n= Part {i} <p{i}>\nSee @p{next} on page #context query(<p{next}>).first().location().page(). Words words.\n",
            next = (i + 1) % 6
        ));
    }
    text
}

#[test]
fn edits_give_typsts_own_pages() {
    let text = references();
    let mut project = project(&text);
    compile(&mut project).unwrap();
    let main = project_file("main.typ").unwrap();
    for part in ["Part 0", "Part 3", "Words words"] {
        let now = project.source(main).unwrap().text().to_string();
        let at = project
            .utf16_position(main, now.find(part).unwrap())
            .unwrap();
        project
            .files
            .edit(main, at, at, "longer heading text ")
            .unwrap();
        let compiled = compile(&mut project).unwrap();
        let seeded = compiled
            .document
            .unwrap_or_else(|| panic!("{:?}", compiled.diagnostics));
        let own = typst::compile::<PagedDocument>(&project).output.unwrap();
        assert_eq!(pages(&seeded), pages(&own), "after editing at {part}");
    }
}

#[test]
fn a_layout_that_never_settles_is_left_to_typst() {
    // Each page count adds a page: there is no answer to settle on.
    let text = "#context for _ in range(query(<end>).len() + counter(page).get().first()) { pagebreak() }\n#metadata(none) <end>\n#context for _ in range(here().page()) { pagebreak() }";
    let mut project = project(text);
    let first = compile(&mut project).unwrap();
    let document = first.document.expect("Typst still gives pages");
    let seed = document.introspector().clone();
    assert!(compile_from(&project, seed).is_none());
    let again = compile(&mut project).unwrap();
    assert!(again.document.is_some());
    assert_eq!(again.diagnostics, first.diagnostics, "Typst's own warnings");
    assert!(again.diagnostics.iter().any(|d| !d.is_error));
}

#[test]
fn errors_after_an_edit_are_typsts_own() {
    let mut project = project("Hello #x");
    assert!(compile(&mut project).unwrap().document.is_none());
    let main = project_file("main.typ").unwrap();
    project.files.set_text(main, "Hello");
    let fine = compile(&mut project).unwrap();
    let seed = fine.document.expect("compiles").introspector().clone();
    project.files.set_text(main, "#y #y");
    let failed = compile_from(&project, seed).expect("settles").output;
    let errors = failed.expect_err("y is unknown");
    let own = typst::compile::<PagedDocument>(&project)
        .output
        .expect_err("y is unknown");
    let messages = |errors: &[typst::diag::SourceDiagnostic]| -> Vec<String> {
        errors.iter().map(|e| e.message.to_string()).collect()
    };
    assert_eq!(messages(&errors), messages(&own));
    assert_eq!(project.main(), main);
}
