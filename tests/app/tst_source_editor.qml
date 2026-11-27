import QtQuick
import QtTest
import PeerType

// ED-01…ED-17, NV-09, CP-01, CP-02: the source editor.
AppCase {
    name: "SourceEditor"

    function lines(n) {
        let t = ""
        for (let i = 1; i <= n; ++i)
            t += "Line " + i + " of the long text.\n"
        return t
    }
    readonly property string doc: "= Source\n\nFirst para word.\nStill first.\n\nSecond para.\n\n"
        + "- one\n- two\n\n+ alpha\n\n" + lines(150)

    FontMetrics { id: fm; font.family: Theme.monoFont; font.pixelSize: Workspace.settings.editorFontSize }
    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        Workspace.settings.editorFontSize = 14
        setText(doc, 0)
        toSource()
        editor.flick.contentY = 0
    }

    // ED-01, CP-01, CP-02
    function test_typing_compiles() {
        place(after("Second para"))
        type(" more")
        verify(text().indexOf("Second para more.") >= 0)
        tryVerify(() => Workspace.compileStatus.indexOf("Compiled") === 0, 3000, Workspace.compileStatus)
        tryVerify(() => caretOf(cursor()).exact === true, 3000, "the new text is on the pages")
    }
    function test_error_count_shows() {
        place(after("Second para."))
        type(" #nosuchthing")
        tryVerify(() => Workspace.errorCount > 0, 3000, "an error")
        verify(preview.pageList.count > 0, "CP-03: the pages stay")
        editor.replaceRange(at(" #nosuchthing"), after(" #nosuchthing"), "")
        settle()
        tryCompare(Workspace, "errorCount", 0, 3000)
    }

    // ED-07
    function test_enter_in_a_list_continues_it_data() {
        return [
            { tag: "bullet", needle: "- two", result: "- two\n- " },
            { tag: "numbered", needle: "+ alpha", result: "+ alpha\n+ " },
        ]
    }
    function test_enter_in_a_list_continues_it(data) {
        place(after(data.needle))
        press(Qt.Key_Return)
        verify(text().indexOf(data.result) >= 0, JSON.stringify(text().slice(at(data.needle) - 5, at(data.needle) + 20)))
        cursorIs(at(data.result) + data.result.length, "after the new marker")
    }
    function test_enter_on_an_empty_item_ends_the_list() {
        place(after("- two"))
        press(Qt.Key_Return)
        press(Qt.Key_Return)
        verify(text().indexOf("- two\n\n") >= 0 && text().indexOf("- \n") < 0, JSON.stringify(text().slice(0, 80)))
    }
    function test_enter_elsewhere_is_a_newline() {
        place(after("First para word."))
        press(Qt.Key_Return)
        verify(text().indexOf("First para word.\n\nStill first.") >= 0, "a plain newline")
    }
    // ED-08
    function test_shift_enter_inserts_a_line_break() {
        place(after("First para word."))
        press(Qt.Key_Return, Qt.ShiftModifier)
        verify(text().indexOf("First para word.\\\nStill first.") >= 0,
               JSON.stringify(text().slice(0, 50)))
    }

    // ED-09
    function test_ctrl_down_and_up_by_paragraphs() {
        place(at("First"))
        press(Qt.Key_Down, Qt.ControlModifier)
        cursorIs(at("Second"), "Ctrl+Down")
        press(Qt.Key_Down, Qt.ControlModifier)
        cursorIs(at("- one"), "Ctrl+Down again")
        press(Qt.Key_Up, Qt.ControlModifier)
        cursorIs(at("Second"), "Ctrl+Up")
        press(Qt.Key_Up, Qt.ControlModifier, 3)
        cursorIs(0, "Ctrl+Up stops at the start")
        press(Qt.Key_Down, Qt.ControlModifier | Qt.ShiftModifier)
        verify(editor.hasSelection, "Shift selects")
        place(at("Line 150"))
        press(Qt.Key_Down, Qt.ControlModifier)
        cursorIs(editor.length, "Ctrl+Down stops at the end")
    }
    // ED-10
    function test_page_down_and_up() {
        place(at("Line 1 "))
        press(Qt.Key_PageDown)
        verify(editor.flick.contentY > 0, "the view moved")
        verify(editor.lineOf(cursor()) > editor.lineOf(at("Line 1 ")) + 10, "the cursor a screen down")
        const line = editor.lineOf(cursor())
        press(Qt.Key_PageUp)
        verify(editor.lineOf(cursor()) < line, "PgUp goes back")
        press(Qt.Key_PageDown, Qt.ShiftModifier)
        verify(editor.hasSelection, "Shift+PgDown selects")
    }
    // ED-11
    function test_wheel_scrolls_four_lines_a_notch() {
        mouseWheel(area, 50, 50, 0, -120)
        settle(50)
        verify(Math.abs(editor.flick.contentY - 4 * fm.height) < 1.5,
               "four lines: " + editor.flick.contentY + " vs " + 4 * fm.height)
        mouseWheel(area, 50, editor.flick.contentY + 50, 0, 600)
        settle(50)
        compare(editor.flick.contentY, 0, "not above the top")
    }
    // ED-12
    function test_ctrl_wheel_font_size() {
        mouseWheel(area, 50, 50, 0, 120, Qt.NoButton, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, 15)
        mouseWheel(area, 50, 50, 0, 60, Qt.NoButton, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, 15, "half a notch: not yet")
        mouseWheel(area, 50, 50, 0, 60, Qt.NoButton, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, 16, "the halves add up")
        for (let i = 0; i < 30; ++i)
            editor.zoomBy(1)
        compare(Workspace.settings.editorFontSize, 32, "at most 32")
        for (let i = 0; i < 40; ++i)
            editor.zoomBy(-1)
        compare(Workspace.settings.editorFontSize, 9, "at least 9")
    }
    // ED-03
    function test_wrap_long_lines() {
        Workspace.settings.wrapLines = false
        const long = "W".repeat(400)
        editor.replaceRange(0, 0, long + "\n")
        settle()
        verify(area.contentWidth > editor.flick.width, "not wrapped")
        Workspace.settings.wrapLines = true
        settle(100)
        verify(area.contentWidth <= editor.flick.width + 1, "wrapped: " + area.contentWidth + " in " + editor.flick.width)
    }
    // ED-13, ED-14
    function test_double_and_triple_click() {
        const r = area.positionToRectangle(at("para word", 2))
        mouseDoubleClickSequence(area, r.x + 1, r.y + r.height / 2)
        settle(50)
        compare(editor.selectedText, "para")
        press(Qt.Key_Escape)
        verify(!editor.hasSelection, "Esc clears it")
    }
    function test_unit_bounds() {
        const w = editor.unitBounds(at("para word", 2), "word")
        compare(text().slice(w.from, w.to), "para")
        const l = editor.unitBounds(at("para word", 2), "line")
        compare(text().slice(l.from, l.to), "First para word.")
        const punct = editor.unitBounds(at("word."), "word")
        compare(text().slice(punct.from, punct.to), "word")
        const start = editor.unitBounds(0, "line")
        compare(text().slice(start.from, start.to), "= Source")
        const end = editor.unitBounds(editor.length, "line")
        compare(end.to, editor.length)
    }
    // ED-04, ED-05, ED-06
    function test_undo_redo_cut_copy_paste() {
        place(after("Second para."))
        type("Q")
        press(Qt.Key_Z, Qt.ControlModifier)
        verify(text().indexOf("para.Q") < 0)
        press(Qt.Key_Z, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("para.Q") >= 0)
        editor.select(at("Second"), after("Second"))
        win.menuAction("copy")
        compare(AppTest.clipboardText(), "Second")
        win.menuAction("cut")
        verify(text().indexOf("\n para.Q") >= 0)
        place(0)
        win.menuAction("paste")
        verify(text().startsWith("Second= Source"))
    }
    function test_right_click_menu() {
        const r = area.positionToRectangle(at("para word"))
        mouseClick(area, r.x + 1, r.y + r.height / 2, Qt.RightButton)
        settle(50)
        tryVerify(() => editor.contextMenu.visible, 2000, "the menu opens")
        editor.contextMenu.close()
    }
    // ED-16
    function test_cursor_blinks_only_on_the_source_side() {
        verify(area.cursorVisible || area.activeFocus)
        toPage()
        compare(editor.side, "page")
        toSource()
        compare(editor.side, "source")
    }
    // NV-09, ED-02
    function test_line_and_column() {
        place(at("Still"))
        const lc = editor.source.lineColumn(cursor())
        compare(lc.line, 4)
        compare(lc.column, 1)
        place(after("Still first."))
        compare(editor.source.lineColumn(cursor()).column, 13)
        compare(editor.lineOf(at("Line 150")), 12 + 150)
    }
    // ED-15: a long text stays editable (the timing guarantee is PF-01/PF-02).
    function test_long_text_typing() {
        let big = doc
        while (big.length < 300000)
            big += lines(200)
        setText(big, 0)
        place(after("Line 77 "))
        const t0 = Date.now()
        type("abc")
        verify(text().indexOf("Line 77 abcof") >= 0, JSON.stringify(text().slice(cursor() - 20, cursor() + 10)))
        verify(Date.now() - t0 < 4000, "typing three keys took " + (Date.now() - t0) + " ms")
    }
}
