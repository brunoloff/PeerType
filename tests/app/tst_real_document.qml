import QtQuick
import QtTest
import PeerType

// The page-side motion on a real document, when one is given: PEERTYPE_TEST_FOLDER (copied
// first: the original is never touched) and PEERTYPE_TEST_FILE (the file to compile, in it).
// Skipped otherwise. From many places, Right and Left must always move on, and Down and Up must
// always go to a lower or higher line on the pages, never back.
AppCase {
    name: "RealDocument"

    readonly property string source: AppTest.env("PEERTYPE_TEST_FOLDER")
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        if (source === "")
            skip("PEERTYPE_TEST_FOLDER is not set")
    }
    function initTestCase() {
        if (source === "")
            return
        launch()
        folder = AppTest.copyFolder(source)
        verify(folder !== "")
        verify(Workspace.openFolder(folder))
        const file = AppTest.env("PEERTYPE_TEST_FILE")
        Workspace.mainFile = file
        openFile(file)
        tryVerify(() => preview.pageList.count > 0, 300000, "the pages: " + Workspace.mainFile + " " + Workspace.compileStatus + " " + Workspace.files.length + " " + editor.path + " "
                  + JSON.stringify(Workspace.diagnostics.slice(0, 3)))
        settle(1000)
        toPage()
    }
    function lensOpen() { return preview.mathLens.isOpen }
    function rank(c) { return c.page * 10000 + c.top }
    // Places spread over the file: every so many lines, and the first of some constructs.
    function starts() {
        const t = text()
        const out = []
        for (const needle of ["#table(", "table.header", "#figure(", "$ ", "#link(", "@", "#footnote", "- ", "= "])
            for (let i = t.indexOf(needle), n = 0; i >= 0 && n < 3; i = t.indexOf(needle, i + 5000), ++n)
                out.push(i + needle.length)
        for (let i = 0; i < t.length; i += Math.floor(t.length / 25))
            out.push(i)
        return out
    }
    readonly property string mainPath: AppTest.env("PEERTYPE_TEST_FILE")
    // The walks start in the main file (a walk may have gone into an included one).
    function start(position) {
        if (editor.path !== mainPath)
            openFile(mainPath)
        place(position)
    }
    // Whether anything shows beyond position in a direction (else the cursor may stay put).
    function shownBeyond(position, direction) {
        const here = caretOf(position)
        for (let p = position + direction; p >= 0 && p <= editor.length; p += direction) {
            const c = caretOf(p)
            if (c.exact && (c.page !== here.page || Math.abs(c.x - here.x) > 0.3 || Math.abs(c.top - here.top) > 0.3))
                return true
        }
        return false
    }
    function context(p) { return JSON.stringify(text().slice(Math.max(0, p - 15), p + 15)) }

    function walkVertical(from, key, steps) {
        start(from)
        if (lensOpen())
            press(Qt.Key_Escape)
        let last = myCaret() ? rank(myCaret()) : -1
        const sign = key === Qt.Key_Down ? 1 : -1
        for (let i = 0; i < steps; ++i) {
            const before = cursor()
            const path = editor.path
            press(key)
            if (lensOpen()) {
                press(key)
                continue
            }
            if (editor.path !== path)
                return // into another file: its own walk
            if (cursor() === before)
                return // the document's edge
            const c = myCaret()
            verify(c !== null, "a caret after " + context(before))
            verify(sign * (rank(c) - last) > 0, (sign > 0 ? "Down" : "Up") + " from " + context(before)
                   + " went to " + context(cursor()) + " " + JSON.stringify(c))
            last = rank(c)
        }
    }
    function walkHorizontal(from, key, steps) {
        start(from)
        let stuck = 0
        for (let i = 0; i < steps; ++i) {
            const before = cursor()
            press(key)
            if (lensOpen())
                continue
            stuck = cursor() === before ? stuck + 1 : 0
            if (stuck > 0 && !shownBeyond(before, key === Qt.Key_Right ? 1 : -1))
                return // the first or last text shown
            verify(stuck < 2, (key === Qt.Key_Right ? "Right" : "Left") + " stuck at " + context(before))
            if (key === Qt.Key_Right)
                verify(cursor() >= before, "Right went back from " + context(before))
            else
                verify(cursor() <= before, "Left went forward from " + context(before))
        }
    }

    function test_down_from_many_places() { for (const s of starts()) walkVertical(s, Qt.Key_Down, 25) }
    function test_up_from_many_places() { for (const s of starts()) walkVertical(s, Qt.Key_Up, 25) }
    function test_right_from_many_places() { for (const s of starts()) walkHorizontal(s, Qt.Key_Right, 60) }
    function test_left_from_many_places() { for (const s of starts()) walkHorizontal(s, Qt.Key_Left, 60) }
}
