//! The engine's safe internals: compiling, diagnostics, rendering, imports and images.

use peertype_typst::compile::{Compiled, compile};
use peertype_typst::paths::project_file;
use peertype_typst::render::render;
use peertype_typst::world::{Options, Project};
use typst::foundations::Bytes;

fn project(main: &str) -> Project {
    let mut project = Project::new(&Options::default());
    project
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    project
}

fn compiled(project: &mut Project) -> Compiled {
    compile(project).expect("the main file exists")
}

#[test]
fn compiles_to_a4_pages() {
    let compiled = compiled(&mut project("= Hello\nWorld"));
    let document = compiled.document.expect("compiling succeeds");
    assert!(
        compiled.diagnostics.is_empty(),
        "{:?}",
        compiled.diagnostics
    );
    let page = &document.pages()[0];
    assert!((page.frame.width().to_pt() - 595.28).abs() < 0.01);
    assert!((page.frame.height().to_pt() - 841.89).abs() < 0.01);
}

#[test]
fn errors_point_at_utf16_ranges() {
    // "ü" is one UTF-16 unit and "😀" two, so `foo` spans 5..8 (but bytes 8..11).
    let compiled = compiled(&mut project("ü😀 #foo"));
    assert!(compiled.document.is_none());
    let error = &compiled.diagnostics[0];
    assert!(error.is_error);
    assert!(error.message.contains("foo"), "{}", error.message);
    assert_eq!(
        (error.path.as_str(), error.start, error.end),
        ("main.typ", 5, 8)
    );
}

#[test]
fn warnings_are_reported_with_successful_compiles() {
    let compiled = compiled(&mut project(
        "#set text(font: \"No Such Font PeerType\")\nHi",
    ));
    assert!(compiled.document.is_some());
    assert!(compiled.diagnostics.iter().any(|diag| !diag.is_error));
}

#[test]
fn missing_main_file_is_not_found() {
    let mut project = Project::new(&Options::default());
    assert!(matches!(
        compile(&mut project),
        Err(peertype_typst::error::Error::NotFound(_))
    ));
}

#[test]
fn renders_pages_onto_white_at_scale() {
    let document = compiled(&mut project("#set page(fill: none)\nInk"))
        .document
        .unwrap();
    let image = render(&document.pages()[0], 0.5).unwrap();
    assert_eq!((image.width, image.height), (298, 421));
    assert_eq!(image.data.len(), 298 * 421 * 4);
    let pixels: Vec<&[u8]> = image.data.chunks_exact(4).collect();
    assert_eq!(
        pixels[0],
        [255, 255, 255, 255],
        "transparent corners become white"
    );
    assert!(
        pixels.iter().any(|pixel| pixel[..3] != [255, 255, 255]),
        "text is drawn"
    );
    assert!(render(&document.pages()[0], 0.0).is_err());
}

#[test]
fn imports_other_in_memory_files() {
    let mut project = project("#import \"lib/defs.typ\": greet\n#greet");
    project
        .files
        .set_text(project_file("lib/defs.typ").unwrap(), "#let greet = [Hi]");
    let compiled = compiled(&mut project);
    assert!(compiled.document.is_some(), "{:?}", compiled.diagnostics);
}

#[test]
fn images_come_from_binary_files() {
    let mut project = project("#image(\"pic.png\", width: 2cm)");
    let compiled_without = compiled(&mut project);
    assert!(
        compiled_without.document.is_none(),
        "the image is missing at first"
    );

    project
        .files
        .set_bytes(project_file("pic.png").unwrap(), Bytes::new(tiny_png()));
    let compiled = compiled(&mut project);
    assert!(compiled.document.is_some(), "{:?}", compiled.diagnostics);
}

/// A 2×2 red PNG.
fn tiny_png() -> Vec<u8> {
    let mut out = Vec::new();
    let mut encoder = png::Encoder::new(&mut out, 2, 2);
    encoder.set_color(png::ColorType::Rgb);
    let mut writer = encoder.write_header().unwrap();
    writer.write_image_data(&[255, 0, 0].repeat(4)).unwrap();
    writer.finish().unwrap();
    out
}

#[test]
fn packages_come_from_the_cache_folder() {
    let dir = std::env::temp_dir().join(format!("peertype-engine-packages-{}", std::process::id()));
    let package = dir.join("preview/demo/0.1.0");
    std::fs::create_dir_all(&package).unwrap();
    std::fs::write(
        package.join("typst.toml"),
        "[package]\nname = \"demo\"\nversion = \"0.1.0\"\nentrypoint = \"lib.typ\"\n",
    )
    .unwrap();
    std::fs::write(package.join("lib.typ"), "#let shout(it) = upper(it)").unwrap();

    let options = Options {
        package_cache_dir: Some(dir.clone()),
        allow_downloads: false,
        ..Options::default()
    };
    let mut with_cache = Project::new(&options);
    let main = "#import \"@preview/demo:0.1.0\": shout\n#shout[hi]";
    with_cache
        .files
        .set_text(project_file("main.typ").unwrap(), main);
    let compiled_with = compiled(&mut with_cache);
    assert!(
        compiled_with.document.is_some(),
        "{:?}",
        compiled_with.diagnostics
    );

    let compiled_without = compiled(&mut project(main));
    assert!(
        compiled_without.document.is_none(),
        "no cache folder, no packages"
    );
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_compile_lists_the_files_it_used() {
    let mut project = Project::new(&Options::default());
    let set = |project: &mut Project, path: &str, text: &str| {
        project.files.set_text(project_file(path).unwrap(), text);
    };
    set(
        &mut project,
        "main.typ",
        "#import \"defs.typ\": name\n#include \"chapter.typ\"\nHello #name @k\n#bibliography(\"refs.bib\")",
    );
    set(&mut project, "defs.typ", "#let name = [there]");
    set(&mut project, "chapter.typ", "= Chapter");
    set(
        &mut project,
        "refs.bib",
        "@book{k, title={T}, author={A}, year={2000}}",
    );
    set(&mut project, "other.typ", "= Not used");
    let expected = ["chapter.typ", "defs.typ", "main.typ", "refs.bib"];
    let first = compile(&mut project).unwrap();
    assert!(first.document.is_some(), "{:?}", first.diagnostics);
    assert_eq!(first.used, expected);
    // Nothing changed: everything comes from Typst's caches, and the list is the same.
    assert_eq!(compile(&mut project).unwrap().used, expected);
}
