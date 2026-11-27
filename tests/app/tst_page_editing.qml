import QtQuick
import QtTest
import PeerType

// PG-01, PG-11, PG-12, PG-13, PG-16, CU-04: editing with the keys while the pages are active.
AppCase {
    name: "PageEditing"

    readonly property string doc: "= Title\n\nOne two three.\n\n- first\n- second\n\n"
        + "+ alpha\n+ beta\n\nWide  gap.\n\nLast.\n"

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        setText(doc, 0)
        toPage()
    }

    function test_typing_edits_the_source_data() {
        return [
            { tag: "start of paragraph", needle: "One", offset: 0, typed: "X", result: "XOne two" },
            { tag: "middle of word", needle: "two", offset: 1, typed: "y", result: "tywo" },
            { tag: "end of paragraph", needle: "three.", offset: 6, typed: " Four", result: "three. Four" },
            { tag: "heading", needle: "Title", offset: 5, typed: "s", result: "= Titles" },
            { tag: "list item", needle: "first", offset: 5, typed: "!", result: "- first!" },
            { tag: "end of file text", needle: "Last.", offset: 5, typed: "x", result: "Last.x" },
        ]
    }
    function test_typing_edits_the_source(data) {
        place(at(data.needle, data.offset))
        type(data.typed)
        verify(text().indexOf(data.result) >= 0, JSON.stringify(text()))
        compare(win.cursorSide, "page", "the pages stay active")
        cursorIs(at(data.result) + data.result.indexOf(data.typed) + data.typed.length, "after the typed text")
        tryVerify(() => myCaret() !== null && myCaret().exact, 3000, "the caret shows after typing")
    }

    // CU-04: a typed space moves the page caret a space on.
    function test_trailing_space_moves_the_caret() {
        place(after("three."))
        const x = myCaret().x
        type(" ")
        tryVerify(() => myCaret().x > x + 1, 3000, "the caret moved a space on: " + myCaret().x + " vs " + x)
    }

    // PG-12
    function test_enter_makes_a_paragraph() {
        place(at("two"))
        const c = myCaret()
        press(Qt.Key_Return)
        verify(text().indexOf("One \n\ntwo three.") >= 0 || text().indexOf("One\n\ntwo") >= 0
               || text().indexOf("One \n\ntwo") >= 0, JSON.stringify(text()))
        tryVerify(() => myCaret().top > c.top + 5, 3000, "the caret on the new line")
    }
    function test_enter_at_end_of_paragraph_puts_caret_on_next_line() {
        place(after("three."))
        const c = myCaret()
        press(Qt.Key_Return)
        verify(text().indexOf("three.\n\n\n\n- first") >= 0, JSON.stringify(text()))
        tryVerify(() => myCaret().top > c.top + 5, 3000,
                  "the caret goes to the start of the new line though nothing is there yet: "
                  + JSON.stringify(myCaret()) + " vs " + JSON.stringify(c))
    }
    function test_enter_in_lists_data() {
        return [
            { tag: "bullet", needle: "first", result: "- first\n- \n- second" },
            { tag: "numbered", needle: "alpha", result: "+ alpha\n+ \n+ beta" },
        ]
    }
    function test_enter_in_lists(data) {
        place(after(data.needle))
        const c = myCaret()
        press(Qt.Key_Return)
        verify(text().indexOf(data.result) >= 0, JSON.stringify(text()))
        tryVerify(() => myCaret().top > c.top + 5, 3000, "the caret on the new item")
        type("new")
        verify(text().indexOf(data.result.replace("\n- \n", "\n- new\n").replace("\n+ \n", "\n+ new\n")) >= 0,
               JSON.stringify(text()))
    }
    function test_enter_on_empty_item_ends_the_list() {
        place(after("second"))
        press(Qt.Key_Return)
        press(Qt.Key_Return)
        verify(text().indexOf("- second\n\n") >= 0 && text().indexOf("- \n") < 0, JSON.stringify(text()))
    }
    // PG-13
    function test_shift_enter_breaks_the_line() {
        place(at("two"))
        const c = myCaret()
        press(Qt.Key_Return, Qt.ShiftModifier)
        verify(text().indexOf("One \\\ntwo") >= 0, JSON.stringify(text()))
        tryVerify(() => myCaret().top > c.top + 5, 3000, "the caret on the next line")
        tryVerify(() => myCaret().x < c.x, 3000, "at its start")
    }
    function test_enter_replaces_selection() {
        editor.select(at("two"), after("two"))
        settle(50)
        press(Qt.Key_Return)
        verify(text().indexOf("One \n\n three.") >= 0, JSON.stringify(text()))
    }

    // PG-16
    function test_backspace_over_a_whitespace_run() {
        place(at("gap"))
        press(Qt.Key_Backspace)
        verify(text().indexOf("Widegap.") >= 0, "the run of two spaces went in one keystroke: " + JSON.stringify(text()))
    }
    function test_backspace_over_a_paragraph_break() {
        place(at("One"))
        press(Qt.Key_Backspace)
        verify(text().indexOf("= TitleOne") >= 0, JSON.stringify(text()))
    }
    function test_backspace_single_character() {
        place(after("two"))
        press(Qt.Key_Backspace)
        verify(text().indexOf("One tw three.") >= 0, JSON.stringify(text()))
    }
    function test_backspace_with_selection() {
        editor.select(at("two"), after("two"))
        settle(50)
        press(Qt.Key_Backspace)
        verify(text().indexOf("One  three.") >= 0, JSON.stringify(text()))
    }
    function test_backspace_at_start_of_file() {
        place(0)
        press(Qt.Key_Backspace)
        compare(text(), doc)
    }
    function test_delete_forward() {
        place(at("two"))
        press(Qt.Key_Delete)
        verify(text().indexOf("One wo three.") >= 0, JSON.stringify(text()))
    }

    // PG-11, ED-05: copy and paste use the source.
    function test_copy_and_paste_use_the_source() {
        place(at("first"))
        editor.select(at("- first"), after("- second"))
        settle(50)
        press(Qt.Key_C, Qt.ControlModifier)
        compare(AppTest.clipboardText(), "- first\n- second")
        place(after("Last."))
        press(Qt.Key_V, Qt.ControlModifier)
        verify(text().endsWith("Last.- first\n- second\n"), JSON.stringify(text()))
    }
    function test_cut_and_select_all() {
        editor.select(at("two"), after("two"))
        settle(50)
        press(Qt.Key_X, Qt.ControlModifier)
        compare(AppTest.clipboardText(), "two")
        verify(text().indexOf("One  three.") >= 0)
        press(Qt.Key_A, Qt.ControlModifier)
        compare(editor.selectionStart, 0)
        compare(editor.selectionEnd, editor.length)
    }
    // ED-04 from the pages.
    function test_undo_and_redo() {
        place(after("three."))
        type("Z")
        verify(text().indexOf("three.Z") >= 0)
        press(Qt.Key_Z, Qt.ControlModifier)
        verify(text().indexOf("three.Z") < 0, "undone")
        press(Qt.Key_Z, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("three.Z") >= 0, "redone")
    }
}
