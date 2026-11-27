import QtQuick
import QtTest
import PeerType

// The base of the app's tests: PeerType's main window, a project to open in it, and ways to
// type, move and click on either side and wait for the pages to catch up. Each test file is
// one TestCase built on this; its tests share one window.
TestCase {
    id: base
    when: windowShown

    property var win: null
    property string folder: ""
    readonly property var editor: win ? win.editorPane : null
    readonly property var preview: win ? win.previewPane : null
    readonly property var area: editor ? editor.textArea : null

    SignalSpy { id: compiles; target: Workspace; signalName: "compiled" }
    SignalSpy { id: caretMoves; target: Workspace.carets; signalName: "caretsChanged" }

    // The main window, made once for the file.
    function launch() {
        if (win)
            return
        Workspace.settings.oneSide = false
        Workspace.settings.pagesWindow = false
        Workspace.settings.wrapLines = true
        Workspace.settings.editorFontSize = 14
        const component = Qt.createComponent("PeerType", "Main")
        verify(component.status === Component.Ready, component.errorString())
        win = component.createObject(null, { width: 1400, height: 900 })
        verify(win !== null)
        focusMain()
    }
    function focusMain() {
        win.requestActivate()
        tryVerify(() => win.active, 5000, "the main window is active")
    }

    // Opens a new project of these files ({path: text}) and binary files from tests/app/data
    // ({path: name}), the editor on `file` (else the main file), and waits for its pages.
    function openProject(files, file, git, data) {
        launch()
        folder = AppTest.makeProject(files, git === true)
        verify(folder !== "", "the project folder was made")
        for (const path in data || {})
            verify(AppTest.copyData(data[path], folder, path), "copied " + path)
        verify(Workspace.openFolder(folder), "the project opens")
        tryVerify(() => editor.path !== "", 5000, "a file is open")
        if (file !== undefined && file !== editor.path)
            openFile(file)
        settle()
        tryVerify(() => preview.pageList.count > 0, 10000, "the pages are compiled: "
                  + Workspace.compileStatus + " " + JSON.stringify(Workspace.diagnostics)
                  + " main " + Workspace.mainFile + " files " + Workspace.files)
        settle()
    }
    function openFile(path) {
        win.openFile(path)
        tryVerify(() => editor.path === path, 5000, "the editor shows " + path)
        tryVerify(() => area.length > 0 || AppTest.readFile(folder, path) === "", 5000)
    }
    // Replaces the whole text of the open file and waits for the pages.
    function setText(text, cursor) {
        editor.replaceRange(0, editor.length, text)
        editor.setCursor(cursor === undefined ? 0 : cursor)
        settle()
    }
    // Waits until the compiles, the carets and Qt.callLater work have stopped for a moment.
    function settle(quietMs) {
        const quiet = quietMs === undefined ? 250 : quietMs
        let last = compiles.count + caretMoves.count
        let still = 0
        for (let i = 0; i < 400 && still < quiet; ++i) {
            wait(25)
            const now = compiles.count + caretMoves.count
            still = now === last ? still + 25 : 0
            last = now
        }
    }

    // The sides.
    function toPage() {
        win.setCursorSide("page")
        editor.forceEditorFocus()
        settle(100)
        compare(win.cursorSide, "page")
    }
    function toSource() {
        win.setCursorSide("source")
        editor.forceEditorFocus() // as a click in the source would
        settle(100)
        compare(win.cursorSide, "source")
    }

    // Keys, to whichever window has the keyboard; each waits for the pages to follow.
    function press(key, modifiers, times) {
        for (let i = 0; i < (times === undefined ? 1 : times); ++i)
            keyClick(key, modifiers === undefined ? Qt.NoModifier : modifiers)
        settle(40)
        caretSettled()
    }
    function type(text) {
        for (const ch of text) {
            if (ch === "\n")
                keyClick(Qt.Key_Return)
            else if (ch === " ")
                keyClick(Qt.Key_Space)
            else
                keyClick(ch)
        }
        settle()
    }
    // Types text exactly (keySequence cannot spell every character).
    function typeRaw(text) {
        for (const ch of text)
            keyClick(ch)
        settle()
    }

    // Text positions.
    function text() { return area.text }
    function cursor() { return editor.cursorPosition }
    function at(needle, offset) {
        const i = text().indexOf(needle)
        verify(i >= 0, "the text has " + needle)
        return i + (offset === undefined ? 0 : offset)
    }
    function after(needle) { return at(needle, needle.length) }
    function place(position) {
        editor.setCursor(position)
        settle(40)
        compare(cursor(), position)
        caretSettled()
    }
    // Waits until my caret on the pages is where the cursor shows (when it shows at all).
    function caretSettled() {
        const wanted = Workspace.carets.caretNear(editor.path, cursor(), myCaret() ? myCaret().page : -1)
        if (wanted.page === undefined)
            return
        tryVerify(() => {
            const c = myCaret()
            return c !== null && c.page === wanted.page && Math.abs(c.x - wanted.x) < 0.01
                   && Math.abs(c.top - wanted.top) < 0.01
        }, 2000, "my caret shows where the cursor is (" + cursor() + "): " + JSON.stringify(myCaret())
           + " vs " + JSON.stringify(wanted))
    }

    // My caret on the pages ({page, x, top, height, exact}), or null.
    function myCaret() {
        // A copy: a map read from a list property stays a live view of that property.
        // Text shown on several pages (a table's repeated header) has a caret on each: the one
        // the keys moved to, else the one nearest the view, as the app takes it.
        const mine = Workspace.carets.carets.filter(c => c.mine)
        if (mine.length === 0)
            return null
        const onPage = preview.motion.onPage
        const chosen = mine.find(c => c.page === onPage) ?? preview.nearestCaret(mine)
        return JSON.parse(JSON.stringify(chosen))
    }
    function caretOf(position) { return Workspace.carets.caretAt(editor.path, position) }

    // A point of a page (points) in the page mouse area's coordinates, the page brought into view.
    function pagePoint(page, x, y) {
        const list = preview.pageList
        let item = list.itemAtIndex(page)
        if (!item) {
            list.positionViewAtIndex(page, ListView.Beginning)
            item = list.itemAtIndex(page)
        }
        verify(item !== null, "page " + page + " is laid out")
        const s = item.pageScale
        let p = item.sheetItem.mapToItem(preview.pageMouseArea, x * s, y * s)
        if (p.y < 0 || p.y > preview.pageMouseArea.height) {
            list.contentY += p.y - preview.pageMouseArea.height / 3
            wait(50)
            p = item.sheetItem.mapToItem(preview.pageMouseArea, x * s, y * s)
        }
        return p
    }
    // A click on the pages where a source position shows.
    function clickPage(position, modifiers, clicks) {
        const c = caretOf(position)
        verify(c.page !== undefined, "position " + position + " shows on the pages")
        const p = pagePoint(c.page, c.x + 0.3, c.top + c.height / 2)
        const area = preview.pageMouseArea
        if (clicks === 2)
            mouseDoubleClickSequence(area, p.x, p.y, Qt.LeftButton, modifiers === undefined ? Qt.NoModifier : modifiers)
        else
            mouseClick(area, p.x, p.y, Qt.LeftButton, modifiers === undefined ? Qt.NoModifier : modifiers)
        settle(150)
    }
    function clickPagePoint(page, x, y, modifiers) {
        const p = pagePoint(page, x, y)
        mouseClick(preview.pageMouseArea, p.x, p.y, Qt.LeftButton, modifiers === undefined ? Qt.NoModifier : modifiers)
        settle(150)
    }

    // Asserts that the cursor is at position (with a message naming what is checked).
    function cursorIs(position, what) {
        compare(cursor(), position, what + ": cursor at " + cursor() + " in "
                + JSON.stringify(text().slice(Math.max(0, cursor() - 12), cursor() + 12)))
    }
}
