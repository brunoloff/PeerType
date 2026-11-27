//! A table long enough to run over several pages, its header repeated on each (PG-03, CU-02,
//! CU-06, CU-10).

mod common;

use common::{Doc, at, compile_main};

const ROWS: usize = 30;

fn table() -> String {
    let mut text = String::from(
        "#set page(width: 10cm, height: 7cm, margin: 1cm)\nBefore.\n#table(\n  columns: 2,\n  table.header([Name], [Value]),\n",
    );
    for row in 1..=ROWS {
        text.push_str(&format!("  [row {row:02}], [v {row:02}],\n"));
    }
    text.push_str(")\nAfter table.\n");
    text
}

fn row(text: &str, row: usize) -> usize {
    at(text, &format!("row {row:02}"))
}

fn setup() -> (String, Doc) {
    let text = table();
    let doc = compile_main(&text);
    assert!(doc.document.pages().len() >= 3, "the table runs over pages");
    (text, doc)
}

#[test]
fn the_repeated_header_has_a_caret_on_every_page() {
    let (text, doc) = setup();
    let pages = doc.document.pages().len();
    let header = doc.carets("main.typ", at(&text, "Name") + 2);
    let on: Vec<usize> = header.iter().map(|c| c.page).collect();
    assert_eq!(on, (0..pages).collect::<Vec<_>>(), "{header:?}");
    assert!(header.iter().all(|c| c.exact));
    // At the same place on each page.
    assert!(
        header
            .windows(2)
            .all(|p| (p[0].top - p[1].top).abs() < 0.01 || p[0].page == 0)
    );
}

#[test]
fn rows_go_down_the_pages_in_order() {
    let (text, doc) = setup();
    let carets: Vec<_> = (1..=ROWS)
        .map(|r| doc.one("main.typ", row(&text, r) + 3))
        .collect();
    assert!(carets.iter().all(|c| c.exact));
    for pair in carets.windows(2) {
        let (a, b) = (pair[0], pair[1]);
        assert!(
            a.page < b.page || (a.page == b.page && a.top < b.top),
            "{a:?} {b:?}"
        );
    }
    let last = doc.document.pages().len() - 1;
    assert_eq!(carets[ROWS - 1].page, last);
    let after = doc.one("main.typ", at(&text, "After") + 1);
    assert_eq!(after.page, last);
    // The table's code shows nothing: its caret stands at text nearby, faded.
    let code = doc.one("main.typ", at(&text, "columns") + 2);
    assert!(!code.exact);
}

#[test]
fn a_selection_over_the_table_covers_each_page_it_runs_over() {
    let (text, doc) = setup();
    let (from, to) = (row(&text, 2), row(&text, ROWS - 1) + 6);
    let areas = doc.selection("main.typ", from..to);
    let (first, last) = (doc.one("main.typ", from).page, doc.one("main.typ", to).page);
    assert!(last > first);
    for page in first..=last {
        let count = areas.iter().filter(|a| a.page == page).count();
        assert!((1..=3).contains(&count), "page {page}: {areas:?}");
    }
}

#[test]
fn a_click_on_a_repeated_header_gives_the_header() {
    let (text, doc) = setup();
    let name = at(&text, "Name");
    for caret in doc.carets("main.typ", name) {
        let hit = doc.hit(caret.page, caret.x + 0.01, caret.top + caret.height / 2.0);
        assert_eq!(hit.map(|h| h.byte), Some(name), "page {}", caret.page);
    }
    let cell = doc.one("main.typ", row(&text, 20));
    let hit = doc.hit(cell.page, cell.x + 0.01, cell.top + cell.height / 2.0);
    assert_eq!(hit.map(|h| h.byte), Some(row(&text, 20)));
}
