//! Where a label points, for following links and references to it.

use peertype_typst::compile::compile;
use peertype_typst::label_place::label_place;
use peertype_typst::paths::project_file;
use peertype_typst::world::{Options, Project};

fn place(main: &str, name: &str) -> Option<(String, usize)> {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    let compiled = compile(&mut project).expect("the main file exists");
    let document = compiled.document.expect("compiling succeeds");
    label_place(&document, &compiled.sources, name)
}

#[test]
fn a_label_points_at_the_first_text_of_what_it_marks() {
    let text = "See #link(<lem>)[here].\n\n#text(style: \"normal\")[#strong[Lemma A] (big).]<lem>\n\n= Intro <intro>\n";
    let (path, at) = place(text, "lem").expect("labelled");
    assert_eq!(path, "main.typ");
    assert_eq!(at, text.find("Lemma A").unwrap());
    let (_, heading) = place(text, "intro").expect("labelled");
    assert_eq!(heading, text.find("Intro").unwrap());
    assert!(place(text, "missing").is_none());
}
