import QtQuick
import QtTest
import PeerType

// CU-05…CU-08, PG-08…PG-10, PG-15, CP-07, CP-08: the mouse on the pages.
AppCase {
    name: "PageMouse"

    function filler(n) {
        let t = ""
        for (let i = 1; i <= n; ++i)
            t += "Filler paragraph number " + i + " with some words to wrap around the page.\n\n"
        return t
    }
    readonly property string mainText: "= Mouse\n\nClick here please, and there too.\n\n"
        + "Second paragraph line.\n\n#include \"part.typ\"\n\n" + filler(60) + "The very end.\n"
    readonly property string partText: "Text of the part.\n"

    function initTestCase() {
        openProject({ "main.typ": mainText, "part.typ": partText })
    }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        if (editor.path !== "main.typ")
            openFile("main.typ")
        // On plain text: on the heading its label card would open under it, over the next line.
        setText(mainText, mainText.indexOf("Second"))
        toSource()
        preview.zoom = 1
        preview.pageList.contentY = preview.pageList.originY - preview.pageList.topMargin
        settle(100)
    }
    function pointOf(position) {
        const c = caretOf(position)
        return pagePoint(c.page, c.x + 0.3, c.top + c.height / 2)
    }

    // CU-06: the cursor goes there, the pages become active, the pages do not jump.
    function test_click_puts_the_cursor_there_data() {
        return [
            { tag: "word start", needle: "here", offset: 0 },
            { tag: "word middle", needle: "please", offset: 3 },
            { tag: "after comma", needle: "and there", offset: 0 },
            { tag: "heading", needle: "Mouse", offset: 2 },
            { tag: "second paragraph", needle: "line.", offset: 1 },
        ]
    }
    function test_click_puts_the_cursor_there(data) {
        const y = preview.pageList.contentY
        clickPage(at(data.needle, data.offset))
        cursorIs(at(data.needle, data.offset), "clicked " + data.tag)
        compare(win.cursorSide, "page")
        compare(preview.pageList.contentY, y, "the pages keep still")
    }
    // CU-07
    function test_ctrl_click_makes_the_source_active() {
        toPage()
        clickPage(at("please", 2), Qt.ControlModifier)
        cursorIs(at("please", 2), "Ctrl+click")
        compare(win.cursorSide, "source")
        verify(win.nameShown, "my name shows")
    }
    // CU-05, ED-17: Ctrl+Enter switches; the name shows for a moment.
    function test_ctrl_enter_switches_sides() {
        place(at("here"))
        press(Qt.Key_Return, Qt.ControlModifier)
        compare(win.cursorSide, "page")
        verify(win.nameShown)
        cursorIs(at("here"), "the cursor stays")
        compare(text(), mainText, "Ctrl+Enter types nothing")
        press(Qt.Key_Return, Qt.ControlModifier)
        compare(win.cursorSide, "source")
        tryCompare(win, "nameShown", false, 3000)
    }
    // CU-08: revealing scrolls the pages to the cursor.
    function test_reveal_scrolls_to_the_cursor() {
        place(at("The very end"))
        compare(win.cursorSide, "source")
        win.menuAction("reveal")
        settle(200)
        compare(win.cursorSide, "page")
        tryVerify(() => preview.inView(myCaret(), 8), 3000, "the caret is in view")
    }
    // A click in an included file's text opens that file there.
    function test_click_in_the_included_file() {
        const c = Workspace.carets.caretAt("part.typ", 5)
        verify(c.page !== undefined, "the part shows")
        clickPagePoint(c.page, c.x + 0.3, c.top + c.height / 2)
        tryCompare(editor, "path", "part.typ")
        tryVerify(() => Math.abs(cursor() - 5) <= 1, 2000, "at the clicked place: " + cursor())
    }
    // A click far down: the source scrolls only to bring the cursor into view.
    function test_click_far_down_scrolls_the_source_to_it() {
        const position = at("Filler paragraph number 50")
        const c = caretOf(position)
        clickPagePoint(c.page, c.x + 0.3, c.top + c.height / 2)
        cursorIs(position, "far down")
        const r = area.positionToRectangle(cursor())
        verify(r.y >= editor.flick.contentY && r.y <= editor.flick.contentY + editor.flick.height,
               "the source shows the cursor")
    }

    // PG-08: dragging selects, mirrored in the source.
    function test_drag_selects() {
        const a = pointOf(at("here"))
        const b = pointOf(at("there"))
        const m = preview.pageMouseArea
        mousePress(m, a.x, a.y)
        mouseMove(m, (a.x + b.x) / 2, (a.y + b.y) / 2)
        mouseMove(m, b.x, b.y)
        mouseRelease(m, b.x, b.y)
        settle(100)
        compare(editor.selectionStart, at("here"))
        compare(editor.selectionEnd, at("there"))
        compare(win.cursorSide, "page")
        verify(Workspace.carets.selections.some(s => s.mine), "drawn on the pages")
    }
    function test_drag_backwards_selects() {
        const a = pointOf(at("there"))
        const b = pointOf(at("here"))
        const m = preview.pageMouseArea
        mousePress(m, a.x, a.y)
        mouseMove(m, (a.x + b.x) / 2, a.y)
        mouseMove(m, b.x, b.y)
        mouseRelease(m, b.x, b.y)
        settle(100)
        compare(editor.selectionStart, at("here"))
        compare(editor.selectionEnd, at("there"))
        cursorIs(at("here"), "the cursor at the drag's end")
    }
    function test_shift_click_extends() {
        clickPage(at("here"))
        clickPage(at("Second"), Qt.ShiftModifier)
        compare(editor.selectionStart, at("here"))
        compare(editor.selectionEnd, at("Second"))
    }
    // PG-15: a drag from one file's text into another's selects nothing.
    function test_drag_across_files_selects_nothing() {
        const a = pointOf(at("Second"))
        const c = Workspace.carets.caretAt("part.typ", 5)
        const b = pagePoint(c.page, c.x, c.top + c.height / 2)
        const m = preview.pageMouseArea
        mousePress(m, a.x, a.y)
        mouseMove(m, a.x + 10, a.y + 5)
        mouseMove(m, b.x, b.y)
        mouseRelease(m, b.x, b.y)
        settle(100)
        compare(editor.path, "main.typ")
        verify(!editor.hasSelection || editor.selectionEnd <= after("Second paragraph line."),
               "nothing selected in another file")
    }

    // PG-09
    // Clicks in a row as a person makes them: the event loop runs between them.
    function clicksAt(p, n) {
        for (let i = 0; i < n; ++i) {
            mousePress(preview.pageMouseArea, p.x, p.y)
            mouseRelease(preview.pageMouseArea, p.x, p.y)
            wait(20)
        }
    }
    function test_double_click_selects_a_word() {
        const p = pointOf(at("please", 2))
        clicksAt(p, 2)
        settle(100)
        compare(editor.selectedText, "please")
        compare(win.cursorSide, "page")
    }
    function test_triple_click_selects_a_line() {
        const p = pointOf(at("please", 2))
        clicksAt(p, 3)
        settle(100)
        compare(editor.selectedText, "Click here please, and there too.")
    }
    function test_double_click_and_drag_by_words() {
        const a = pointOf(at("here", 1))
        const b = pointOf(at("there", 2))
        const m = preview.pageMouseArea
        clicksAt(a, 1)
        mousePress(m, a.x, a.y)
        mouseMove(m, a.x + 20, a.y)
        mouseMove(m, b.x, b.y)
        mouseRelease(m, b.x, b.y)
        settle(100)
        compare(editor.selectedText, "here please, and there")
    }

    // PG-10: the right button: the cursor moves there first unless inside the selection.
    function test_right_click_outside_the_selection_moves_the_cursor() {
        editor.select(at("Click"), after("Click"))
        settle(50)
        const p = pointOf(at("there", 2))
        mouseClick(preview.pageMouseArea, p.x, p.y, Qt.RightButton)
        settle(100)
        cursorIs(at("there", 2), "the cursor went there")
        tryVerify(() => preview.pageMenu.visible, 2000, "the menu shows")
        preview.pageMenu.close()
    }
    function test_right_click_inside_the_selection_keeps_it() {
        editor.select(at("here"), after("please"))
        settle(50)
        const p = pointOf(at("please", 2))
        mouseClick(preview.pageMouseArea, p.x, p.y, Qt.RightButton)
        settle(100)
        compare(editor.selectedText, "here please")
        tryVerify(() => preview.pageMenu.visible, 2000, "the menu shows")
        preview.pageMenu.close()
    }

    // CP-07: zoom with Ctrl+wheel, the zoom bar's steps and the shortcuts, within 25%…400%.
    function test_ctrl_wheel_zooms() {
        const m = preview.pageMouseArea
        mouseWheel(m, 100, 100, 0, 120, Qt.NoButton, Qt.ControlModifier)
        settle(50)
        verify(Math.abs(preview.zoom - 1.1) < 0.01, "zoomed in: " + preview.zoom)
        mouseWheel(m, 100, 100, 0, -240, Qt.NoButton, Qt.ControlModifier)
        settle(50)
        verify(preview.zoom < 1, "zoomed out: " + preview.zoom)
    }
    function test_zoom_limits() {
        preview.zoomBy(100)
        compare(preview.zoom, 4)
        preview.zoomBy(-100)
        compare(preview.zoom, 0.25)
    }
    function test_zoom_shortcuts_act_on_the_active_side() {
        toPage()
        const size = Workspace.settings.editorFontSize
        press(Qt.Key_Plus, Qt.ControlModifier)
        verify(preview.zoom > 1, "the pages zoomed: " + preview.zoom)
        compare(Workspace.settings.editorFontSize, size, "not the source")
        press(Qt.Key_0, Qt.ControlModifier)
        compare(preview.zoom, 1)
        toSource()
        press(Qt.Key_Plus, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, size + 1, "the source's font grew")
        compare(preview.zoom, 1)
        press(Qt.Key_Minus, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, size)
        press(Qt.Key_0, Qt.ControlModifier)
        compare(Workspace.settings.editorFontSize, 14)
    }
    function test_pages_get_wider_with_zoom() {
        const item = preview.pageList.itemAtIndex(0)
        const w = item.sheetItem.width
        preview.zoom = 2
        settle(100)
        verify(Math.abs(item.sheetItem.width - 2 * w) < 2, "twice as wide")
        preview.zoom = 1
    }

    // CP-08: 120 px a notch.
    function test_wheel_scrolls_the_pages() {
        const list = preview.pageList
        const y = list.contentY
        mouseWheel(preview.pageMouseArea, 100, 100, 0, -120)
        settle(50)
        compare(list.contentY, y + 120)
        mouseWheel(preview.pageMouseArea, 100, 100, 0, 120)
        settle(50)
        compare(list.contentY, y)
        mouseWheel(preview.pageMouseArea, 100, 100, 0, 1200)
        settle(50)
        compare(list.contentY, y, "no further than the top")
    }
}
