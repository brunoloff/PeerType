import QtQuick
import QtTest
import PeerType

// LK-01…LK-07: the link card on the pages.
AppCase {
    name: "LinkCard"

    readonly property string doc: "= Links\n\nBefore #link(\"https://a.org\")[the site] after.\n\n"
        + "See #link(<goal>)[the goal] here.\n\nBare https://bare.org/x end.\n\n"
        + "== Goal <goal>\n\nGoal text.\n"
    readonly property var card: preview ? preview.linkCard : null

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        setText(doc, 0)
        toPage()
    }
    function fieldOf() {
        const f = findChild(card.cardItem, "linkField")
        verify(f !== null, "the card has its field")
        return f
    }

    function test_opens_on_links_data() {
        return [
            { tag: "address body start", needle: "the site", offset: 0, open: true },
            { tag: "address body middle", needle: "the site", offset: 4, open: true },
            { tag: "address body end", needle: "the site", offset: 8, open: true },
            { tag: "label link", needle: "the goal", offset: 3, open: true },
            { tag: "bare url", needle: "bare.org", offset: 2, open: true },
            { tag: "plain text before", needle: "Before", offset: 2, open: false },
            { tag: "plain text after", needle: "after.", offset: 2, open: false },
            { tag: "heading", needle: "Goal <goal>", offset: 1, open: false },
        ]
    }
    function test_opens_on_links(data) {
        place(at(data.needle, data.offset))
        tryCompare(card, "isOpen", data.open, 2000)
    }

    function test_closes_on_source_side() {
        place(at("the site", 2))
        tryCompare(card, "isOpen", true)
        toSource()
        tryCompare(card, "isOpen", false)
    }

    function test_field_shows_destination_data() {
        return [
            { tag: "address", needle: "the site", shown: "https://a.org" },
            { tag: "label", needle: "the goal", shown: "<goal>" },
            { tag: "bare", needle: "bare.org", shown: "https://bare.org/x" },
        ]
    }
    function test_field_shows_destination(data) {
        place(at(data.needle, 2))
        tryCompare(card, "isOpen", true)
        tryCompare(fieldOf(), "text", data.shown)
    }

    // LK-02, and the bug: after editing the destination, leaving the link and coming back showed
    // the old destination in the field although the source had the new one.
    function test_edit_destination_then_come_back() {
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        const field = fieldOf()
        field.forceActiveFocus()
        field.selectAll()
        typeRaw("https://b.net")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("#link(\"https://b.net\")[the site]") >= 0, "the source changed")
        compare(win.cursorSide, "page")
        place(at("Before", 1))
        tryCompare(card, "isOpen", false)
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        tryCompare(fieldOf(), "text", "https://b.net")
        // And with the keys, from the text after the link.
        place(at("after.", 2))
        tryCompare(card, "isOpen", false)
        press(Qt.Key_Left, Qt.NoModifier, 4)
        tryCompare(card, "isOpen", true)
        tryCompare(fieldOf(), "text", "https://b.net")
    }

    // The source changes the destination (another person, or the source side): the field follows.
    function test_field_follows_source_edits() {
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        const from = at("https://a.org")
        editor.replaceRange(from, from + "https://a.org".length, "https://c.io")
        settle()
        tryCompare(fieldOf(), "text", "https://c.io")
    }

    function test_edit_label_destination() {
        place(at("the goal", 3))
        tryCompare(card, "isOpen", true)
        const field = fieldOf()
        field.forceActiveFocus()
        field.selectAll()
        typeRaw("<other>")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("#link(<other>)[the goal]") >= 0, "the label is written as-is")
    }

    function test_escape_restores() {
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        const field = fieldOf()
        field.forceActiveFocus()
        field.selectAll()
        typeRaw("junk")
        keyClick(Qt.Key_Escape)
        settle()
        compare(field.text, "https://a.org")
        verify(text().indexOf("#link(\"https://a.org\")") >= 0)
    }

    // LK-04
    function test_remove_link() {
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        card.unlink()
        settle()
        verify(text().indexOf("Before the site after.") >= 0, text())
        cursorIs(at("the site", 3), "the cursor stays in the text")
    }

    // LK-05: typing goes to the link's text.
    function test_typing_edits_body() {
        place(at("the site", 3))
        tryCompare(card, "isOpen", true)
        type("x")
        verify(text().indexOf("[thex site]") >= 0, text())
        verify(card.isOpen)
    }

    // LK-06: Go to on a label link.
    function test_go_to_label() {
        place(at("the goal", 3))
        tryCompare(card, "isOpen", true)
        verify(card.labelTarget !== null)
        const target = card.labelTarget
        compare(target.path, "main.typ")
        verify(target.position >= at("Goal <goal>") - 3 && target.position <= at("Goal <goal>") + 4,
               "goes to the heading, at " + target.position)
    }

    // LK-07: a new link from a selection on the pages.
    function test_new_link_from_selection() {
        editor.select(at("Goal text", 0), at("Goal text", 4))
        settle()
        keyClick(Qt.Key_K, Qt.ControlModifier | Qt.ShiftModifier)
        settle()
        verify(text().indexOf("#link(\"https://\")[Goal]") >= 0, text())
        tryCompare(card, "isOpen", true)
        const field = fieldOf()
        tryVerify(() => field.activeFocus, 2000, "the address field has the keyboard")
        compare(field.selectedText, "https://", "the address is selected for typing")
        typeRaw("https://example.com")
        keyClick(Qt.Key_Return)
        settle()
        verify(text().indexOf("#link(\"https://example.com\")[Goal]") >= 0, text())
    }
}
