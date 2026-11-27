import QtQuick
import QtTest
import PeerType

// LY-01…LY-08, LY-14, FM-15, CU-05: the three layouts, and the page side working in each.
AppCase {
    name: "Layouts"

    readonly property string doc: "= Layouts\n\nSome words here.\n\nMore words there.\n\nThe last one.\n"

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        setLayout("split")
        setText(doc, 0)
        place(at("words here"))
        toSource()
    }
    function cleanupTestCase() { setLayout("split") }
    function setLayout(which) {
        win.menuAction("layout-" + which)
        settle(150)
        if (which !== "windows")
            focusMain()
    }
    function layouts() {
        return [{ tag: "side by side", layout: "split" }, { tag: "one side", layout: "one" },
                { tag: "windows", layout: "windows" }]
    }

    // LY-14
    function test_next_layout_cycles() {
        press(Qt.Key_Backslash, Qt.ControlModifier)
        verify(Workspace.settings.oneSide && !Workspace.settings.pagesWindow, "one side at a time")
        verify(win.oneSide)
        press(Qt.Key_Backslash, Qt.ControlModifier)
        verify(!Workspace.settings.oneSide && Workspace.settings.pagesWindow, "separate windows")
        tryVerify(() => win.pagesWindowItem.visible, 2000)
        focusMain()
        press(Qt.Key_Backslash, Qt.ControlModifier)
        verify(!Workspace.settings.oneSide && !Workspace.settings.pagesWindow, "side by side again")
        tryVerify(() => !win.pagesWindowItem.visible, 2000)
    }

    // LY-01: both sides show; LY-02: only the active one.
    function test_side_by_side_shows_both() {
        verify(editor.visible && preview.visible)
        verify(preview.width > 200 && editor.width > 200, "both have room")
    }
    function test_one_side_shows_the_active_side() {
        setLayout("one")
        toPage()
        tryVerify(() => preview.parent.opacity === 1, 2000, "the pages cover the editor")
        toSource()
        tryVerify(() => !preview.parent.visible, 2000, "the pages hide on the source side")
    }
    // LY-03
    function test_separate_windows() {
        setLayout("windows")
        tryVerify(() => win.pagesWindowItem.visible, 2000)
        compare(preview.Window.window, win.pagesWindowItem, "the pages are in their own window")
        toPage()
        tryVerify(() => win.pagesWindowItem.active, 3000, "the pages window comes forward")
        press(Qt.Key_Return, Qt.ControlModifier)
        compare(win.cursorSide, "source")
        tryVerify(() => win.active, 3000, "Ctrl+Enter brings the source window forward")
    }
    // LY-04
    function test_closing_the_pages_window_goes_back_to_side_by_side() {
        setLayout("windows")
        tryVerify(() => win.pagesWindowItem.visible, 2000)
        win.pagesWindowItem.close()
        settle(100)
        verify(!Workspace.settings.pagesWindow)
        compare(preview.Window.window, win, "the pages are back beside the source")
    }

    // On the pages in every layout: typing, the arrows and Enter edit and move as on the pages.
    function test_page_side_works_in_every_layout_data() { return layouts() }
    function test_page_side_works_in_every_layout(data) {
        setLayout(data.layout)
        place(after("Some"))
        toPage()
        if (data.layout === "windows")
            tryVerify(() => win.pagesWindowItem.active, 3000)
        type("X")
        verify(text().indexOf("SomeX words") >= 0, "typing edits the source: " + JSON.stringify(text()))
        press(Qt.Key_Down)
        verify(cursor() >= at("More") && cursor() <= after("More words there."), "Down by the pages: " + cursor())
        press(Qt.Key_End)
        verify(cursor() >= after("there.") - 1, "End: " + cursor())
        press(Qt.Key_Return)
        verify(text().indexOf("there.\n\n") >= 0, "Enter: a paragraph")
        press(Qt.Key_Return, Qt.ControlModifier)
        compare(win.cursorSide, "source")
    }
    // FM-15: the formatting shortcuts in each layout, on either side.
    function test_format_shortcut_in_every_layout_data() { return layouts() }
    function test_format_shortcut_in_every_layout(data) {
        setLayout(data.layout)
        editor.select(at("words"), after("words"))
        settle(50)
        toPage()
        if (data.layout === "windows")
            tryVerify(() => win.pagesWindowItem.active, 3000)
        press(Qt.Key_B, Qt.ControlModifier)
        verify(text().indexOf("Some *words* here.") >= 0, JSON.stringify(text()))
    }
    // LY-08 in each layout: zoom acts on the active side.
    function test_zoom_in_every_layout_data() { return layouts() }
    function test_zoom_in_every_layout(data) {
        setLayout(data.layout)
        preview.zoom = 1
        toPage()
        if (data.layout === "windows")
            tryVerify(() => win.pagesWindowItem.active, 3000)
        press(Qt.Key_Plus, Qt.ControlModifier)
        verify(preview.zoom > 1, "the pages zoomed")
        press(Qt.Key_0, Qt.ControlModifier)
        compare(preview.zoom, 1)
    }

    // LY-06, LY-07
    function test_side_panels() {
        for (const name of ["outline", "search", "history", "files"]) {
            win.railChosen(name)
            compare(win.panel, name)
            verify(win.sidebarOpen)
        }
        win.railChosen("files")
        verify(!win.sidebarOpen, "a click on the open panel's tab hides it")
        win.railChosen("outline")
        verify(win.sidebarOpen && win.panel === "outline", "any tab brings it back")
        win.menuAction("sidebar")
        verify(!win.sidebarOpen, "View → Hide side panel")
        win.menuAction("sidebar")
        verify(win.sidebarOpen)
        win.showPanel("files")
    }
    // History needs both sides: one side at a time does not apply there.
    function test_history_shows_both_sides_in_one_side_layout() {
        setLayout("one")
        win.showPanel("history")
        verify(!win.oneSide)
        win.showPanel("files")
        verify(win.oneSide)
    }

    // LY-05: the layout is kept in the settings (and so on restart).
    function test_layout_is_remembered() {
        setLayout("one")
        verify(Workspace.settings.oneSide)
        const saved = AppTest.readFile(AppTest.dataFolder(), "settings.json")
        verify(JSON.parse(saved).oneSide === true, "saved: " + saved)
    }
}
