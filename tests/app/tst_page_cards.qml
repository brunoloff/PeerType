import QtQuick
import QtTest
import PeerType
import "../../src/ui/qml/Cards.js" as Cards
import "../../src/ui/qml/Tables.js" as Tables

// WG-01…WG-10: the cards that open on the pages at the cursor, and editing through them.
AppCase {
    name: "PageCards"

    readonly property string doc: "#set heading(numbering: \"1.\")\n= Intro <intro>\n\n"
        + "#block(width: 50%, fill: red)[Boxed words here.]\n\n"
        + "See @intro and @knuth for more.\n\n"
        + "Note#footnote[The note text.] after.\n\n"
        + "#table(\n  columns: 2,\n  [A1], [B1],\n  [A2], [B2],\n)\n\n"
        + "#figure(image(\"pic.png\", width: 40%), caption: [A pic]) <fig>\n\n"
        + "#v(2em)\n\nAfter space.\n\n"
        + "#let made = [Generated words]\n#made\n\n"
        + "#figure(table(columns: 2, [T1], [T2]), caption: [Table cap]) <tab>\n\n"
        + "== Second\n\n#bibliography(\"refs.bib\")\n"
    readonly property string bib: "@book{knuth, title={The Art of Programming}, author={Knuth, Donald}, year={1968}}\n"
        + "@article{lamport, title={LaTeX Notes}, author={Lamport, Leslie}, year={1986}}\n"
    readonly property var cards: preview ? preview.pageCards : null

    function initTestCase() {
        openProject({ "main.typ": doc, "refs.bib": bib }, "main.typ", false, { "pic.png": "pixel.png" })
        verify(Workspace.errorCount === 0, JSON.stringify(Workspace.diagnostics))
    }
    function init() {
        failOnWarning(/TypeError|ReferenceError/) // a card must never see another card's place
        setText(doc, 0)
        place(at("After space"))
        toPage()
    }
    function cardAt(position) {
        place(position)
        settle(100)
        return cards.isOpen ? cards.kind : ""
    }

    function test_which_card_data() {
        return [
            { tag: "inspector in a block", needle: "Boxed", offset: 2, kind: "inspector" },
            { tag: "reference", needle: "@intro", offset: 2, kind: "ref" },
            { tag: "citation", needle: "@knuth", offset: 2, kind: "cite" },
            { tag: "footnote", needle: "note text", offset: 2, kind: "footnote" },
            { tag: "table cell", needle: "A1", offset: 1, kind: "table" },
            { tag: "figure caption", needle: "A pic", offset: 1, kind: "figure" },
            { tag: "heading", needle: "Intro", offset: 2, kind: "label" },
            { tag: "text made by a let", needle: "Generated words", offset: 2, kind: "generated" },
            { tag: "plain text", needle: "After space", offset: 2, kind: "" },
            { tag: "text after a footnote", needle: "after.", offset: 2, kind: "" },
            { tag: "file start", needle: "#set", offset: 0, kind: "" },
        ]
    }
    function test_which_card(data) {
        compare(cardAt(at(data.needle, data.offset)), data.kind)
    }
    function test_no_card_on_the_source_side() {
        toSource()
        compare(cardAt(at("Boxed", 2)), "")
    }
    function test_no_card_with_a_selection() {
        place(at("Boxed", 2))
        verify(cards.isOpen)
        editor.select(at("Boxed"), after("Boxed"))
        settle(50)
        verify(!cards.isOpen)
    }
    // The cards sit under the cursor's line; the inspector under the whole call.
    function test_card_placement() {
        place(at("Boxed", 2))
        const c = myCaret()
        compare(cards.page, c.page)
        const call = cards.call
        const areas = Workspace.carets.areasOf("main.typ", call.range.start, call.range.end)
        const bottom = Math.max(...areas.filter(a => a.page === c.page).map(a => a.y + a.height))
        verify(cards.topPt >= bottom - 0.5, "under the block: " + cards.topPt + " vs " + bottom)
        place(at("@intro", 2))
        verify(Math.abs(cards.topPt - (myCaret().top + myCaret().height)) < 0.5, "under the line")
    }

    // WG-01: changing an argument through the inspector's edit.
    function test_inspector_edits_an_argument() {
        place(at("Boxed", 2))
        compare(cards.call.name, "block")
        const edit = Cards.setArg(cards.call, "width", "70%", (a, b) => editor.textRange(a, b))
        cards.applyEdit(edit)
        settle()
        verify(text().indexOf("#block(width: 70%, fill: red)") >= 0, JSON.stringify(text().slice(30, 80)))
        verify(cards.isOpen, "still open")
    }
    // WG-02: markers for calls that draw nothing; clicking one puts the cursor in the call.
    function test_spacer_markers() {
        const markers = preview.pageCards.markers
        tryVerify(() => markers.places.length > 0, 3000, "a marker for #v")
        const m = markers.places[0]
        compare(text().slice(m.start, m.start + 3), "#v(")
        clickPagePoint(m.page, m.x + 4, m.y + 4)
        cursorIs(m.start + 1, "the cursor goes into the call")
        compare(cards.kind, "inspector")
        compare(cards.call.name, "v")
    }
    // WG-03
    function test_table_strip_inserts_a_row() {
        place(at("A1", 1))
        compare(cards.kind, "table")
        cards.cardContent.run((m, c) => Tables.insertRow(m, c, true))
        settle()
        verify(/\[A1\], \[B1\],\s*\[\], \[\],\s*\[A2\]/.test(text()), JSON.stringify(text().slice(at("#table"), at("#table") + 70)))
    }
    function test_table_strip_deletes_a_column() {
        place(at("B2", 1))
        cards.cardContent.run((m, c) => Tables.deleteColumn(m, c))
        settle()
        verify(text().indexOf("[B1]") < 0 && text().indexOf("[A1]") >= 0, JSON.stringify(text().slice(at("#table"), at("#table") + 60)))
    }
    // WG-04
    function test_reference_card_renames_and_goes_to() {
        place(at("@intro", 2))
        compare(cards.kind, "ref")
        const card = cards.cardContent
        verify(card.target !== null, "the label is known")
        card.rename("fig")
        settle()
        verify(text().indexOf("See @fig and") >= 0, "the reference points elsewhere")
    }
    // WG-05
    function test_citation_card_knows_the_entry() {
        place(at("@knuth", 2))
        compare(cards.kind, "cite")
        const card = cards.cardContent
        verify(card.entry !== null, "the .bib entry is found")
        compare(card.entry.title, "The Art of Programming")
        card.setKey("lamport")
        settle()
        verify(text().indexOf("@lamport for more") >= 0, JSON.stringify(text().slice(at("See"), at("See") + 40)))
    }
    // WG-06: renaming a label updates every reference.
    function test_label_chip_renames_everywhere() {
        place(at("Intro", 2))
        compare(cards.kind, "label")
        const field = findChild(cards.cardContent, "labelField")
        verify(field !== null)
        compare(field.text, "intro")
        field.forceActiveFocus()
        field.selectAll()
        typeRaw("start")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("= Intro <start>") >= 0, "the label")
        verify(text().indexOf("See @start and") >= 0, "the reference")
        compare(win.cursorSide, "page")
    }
    function test_label_chip_adds_a_label() {
        place(at("Second", 2))
        compare(cards.kind, "label")
        const field = findChild(cards.cardContent, "labelField")
        compare(field.text, "")
        field.forceActiveFocus()
        typeRaw("sec2")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("== Second <sec2>") >= 0, JSON.stringify(text().slice(at("== Second"), at("== Second") + 20)))
    }
    // WG-07
    function test_figure_card_sets_the_width() {
        place(at("A pic", 1))
        compare(cards.kind, "figure")
        const card = cards.cardContent
        verify(card.image !== null)
        compare(card.widthValue.number, 40)
        card.setArg(card.image, "width", "60%")
        settle()
        verify(text().indexOf("image(\"pic.png\", width: 60%)") >= 0, JSON.stringify(text().slice(at("#figure"), at("#figure") + 50)))
    }
    // WG-08
    function test_footnote_card_edits_the_note() {
        place(at("note text", 2))
        compare(cards.kind, "footnote")
        const field = findChild(cards.cardContent, "footnoteField")
        compare(field.text, "The note text.")
        field.forceActiveFocus()
        field.selectAll()
        typeRaw("New note.")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("#footnote[New note.]") >= 0, JSON.stringify(text().slice(at("Note"), at("Note") + 30)))
        verify(!field.activeFocus, "the keyboard goes back")
    }
    // WG-09
    function test_style_panel_lists_and_adds_rules() {
        win.showPanel("style")
        const panel = win.sidePanelItem.stylePanel
        tryVerify(() => panel.rules.length === 1, 2000, "the set rule is listed")
        compare(panel.rules[0].name, "heading")
        panel.addRule("text")
        settle()
        verify(text().indexOf("#set heading(numbering: \"1.\")\n#set text()") >= 0, JSON.stringify(text().slice(0, 60)))
        compare(panel.rules.length, 2)
        win.showPanel("files")
    }
    // WG-10: Ctrl+Enter from generated text goes to the source.
    function test_generated_card_to_source() {
        place(at("Generated words", 2))
        compare(cards.kind, "generated")
        cards.toSource()
        settle(100)
        compare(win.cursorSide, "source")
    }
    // The cards follow the text: an edit elsewhere keeps the card on the same construct.
    function test_card_follows_edits_before_it() {
        place(at("note text", 2))
        compare(cards.kind, "footnote")
        editor.replaceRange(0, 0, "// comment\n")
        settle()
        compare(cards.kind, "footnote")
        compare(findChild(cards.cardContent, "footnoteField").text, "The note text.")
    }
    // Moving between places that call for different cards: each card only ever sees its own.
    function test_card_changes_cleanly() {
        const places = [at("T1", 1), at("Table cap", 2), at("A1", 1), at("A pic", 1), at("note text", 2),
                        at("@intro", 2), at("Boxed", 2), at("T2", 1), at("Intro", 2), at("@knuth", 2), at("T1", 1)]
        for (const p of places)
            place(p)
        compare(cards.kind, "table")
    }
}
