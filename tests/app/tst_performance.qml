import QtQuick
import QtTest
import PeerType

// PF-01…PF-06, ED-15, CP-09: a document of about 330 KB over many pages stays quick. The bounds
// are several times the measured times (docs/features.md), so that a slow test machine passes
// while a regression to whole-document work per keystroke fails.
AppCase {
    name: "Performance"

    function section(i) {
        let t = "== Section " + i + " <s" + i + ">\n\n"
        for (let p = 0; p < 6; ++p)
            t += "Paragraph " + p + " of section " + i + " has *bold*, _emph_ and $x_" + p + " + y^2$ "
                 + "with a #link(<s" + i + ">)[link] and words to wrap over the line, again and again.\n\n"
        t += "#table(columns: 3, [a], [b], [c], [d], [e], [f])\n\n$ sum_(k=1)^n k = (n(n+1)) / 2 $\n\n"
        return t
    }
    property string big: ""

    function initTestCase() {
        let t = "#set heading(numbering: \"1.\")\n= Big\n\n"
        for (let i = 1; t.length < 330000; ++i)
            t += section(i)
        big = t
        openProject({ "main.typ": big })
        tryVerify(() => preview.pageList.count > 50, 30000, "many pages: " + preview.pageList.count)
    }
    function init() { toPage() }

    // PF-01, PF-02: a keystroke on a late page reaches the pages quickly.
    function test_keystroke_to_page() {
        place(at("Paragraph 3 of section 60 "))
        const before = Workspace.compileMs
        const t0 = Date.now()
        keyClick("Z")
        tryVerify(() => text().indexOf("ZParagraph 3 of section 60") >= 0, 1000)
        tryVerify(() => caretOf(cursor()).exact === true && myCaret() !== null
                  && Math.abs(myCaret().x - caretOf(cursor()).x) < 0.01, 5000, "the page shows it")
        const elapsed = Date.now() - t0
        verify(elapsed < 1500, "keystroke to page took " + elapsed + " ms")
        verify(Workspace.compileMs < 1000, "compile took " + Workspace.compileMs + " ms (was " + before + ")")
    }
    // PF-03
    function test_caret_placement() {
        const position = at("Paragraph 2 of section 40")
        const t0 = Date.now()
        for (let i = 0; i < 50; ++i)
            caretOf(position + (i % 10))
        const each = (Date.now() - t0) / 50
        verify(each < 30, "a caret took " + each + " ms")
    }
    // PF-04
    function test_selection_across_pages() {
        const from = at("Paragraph 0 of section 20")
        const to = at("Paragraph 0 of section 24")
        const t0 = Date.now()
        const areas = Workspace.carets.areasOf("main.typ", from, to)
        const elapsed = Date.now() - t0
        verify(areas.length > 3, "areas: " + areas.length)
        verify(new Set(areas.map(a => a.page)).size >= 2, "across pages")
        verify(elapsed < 300, "the selection took " + elapsed + " ms")
    }
    // PF-06: fast typing does not queue a compile per key.
    function test_fast_typing_joins_compiles() {
        place(at("Paragraph 1 of section 30 "))
        const spy = Qt.createQmlObject("import QtTest; SignalSpy { signalName: \"compiled\" }", this)
        spy.target = Workspace
        for (const ch of "quickly")
            keyClick(ch)
        settle(400)
        verify(text().indexOf("quicklyParagraph 1 of section 30") >= 0)
        verify(spy.count >= 1 && spy.count <= "quickly".length, "compiles: " + spy.count)
        spy.destroy()
    }
    // PF-02, CU-09: moving the cursor through a late page with the keys stays quick.
    function test_motion_on_a_late_page() {
        place(at("Paragraph 0 of section 70"))
        const t0 = Date.now()
        for (let i = 0; i < 10; ++i)
            keyClick(Qt.Key_Down)
        settle(50)
        const elapsed = Date.now() - t0
        verify(elapsed < 3000, "ten Downs took " + elapsed + " ms")
        verify(preview.inView(myCaret(), 0), "the pages followed")
    }
}
