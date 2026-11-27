import QtQuick
import QtTest
import PeerType

// NV-01…NV-09, CP-13: the outline, search, the command palette and the problems list.
AppCase {
    name: "Navigation"

    readonly property string mainText: "= Intro <intro>\n\nAlpha tensor words.\n\n"
        + "#heading(level: 2)[Called heading]\n\nSee #link(<intro>)[it].\n\n"
        + "#figure([Boxed], caption: [Fig]) <fig>\n\n#include \"part.typ\"\n\n== Last\n\nThe tensor end.\n"
    readonly property string partText: "= Part heading\n\nA tensor in the part.\n"

    function initTestCase() { openProject({ "main.typ": mainText, "part.typ": partText }) }
    function init() {
        if (editor.path !== "main.typ")
            openFile("main.typ")
        setText(mainText, 0)
        toSource()
        tryVerify(() => Workspace.outline.length > 0, 3000)
    }

    // NV-01
    function test_outline_entries() {
        const o = Workspace.outline
        const headings = o.filter(e => e.kind === "heading").map(e => e.text)
        verify(headings.indexOf("Intro") >= 0 && headings.indexOf("Called heading") >= 0
               && headings.indexOf("Last") >= 0 && headings.indexOf("Part heading") >= 0, JSON.stringify(headings))
        compare(o.find(e => e.text === "Called heading").level, 2)
        verify(o.some(e => e.kind === "figure"), "figures listed")
        const labels = o.filter(e => e.kind === "label")
        compare(labels.filter(e => e.text === "intro").length, 1, "a label where defined, not in #link(<intro>)")
        verify(labels.some(e => e.text === "fig"))
        compare(o[0].path, "main.typ", "the main file first")
    }
    // NV-02: a jump moves both sides.
    function test_outline_jump() {
        const entry = Workspace.outline.find(e => e.text === "Last")
        win.showPanel("outline")
        win.openFile(entry.path, entry.position)
        settle(200)
        cursorIs(entry.position, "the editor goes there")
        tryVerify(() => preview.inView(caretOf(entry.position), 0), 2000, "the pages show it")
        win.showPanel("files")
    }
    function test_outline_jump_to_another_file() {
        const entry = Workspace.outline.find(e => e.text === "Part heading")
        win.openFile(entry.path, entry.position)
        tryCompare(editor, "path", "part.typ")
        settle(200)
        cursorIs(entry.position, "in the part")
    }
    // NV-05, NV-06
    function test_search() {
        const hits = Workspace.search("tensor", "main.typ")
        compare(hits.length, 3)
        compare(hits[0].path, "main.typ", "the current file's matches first")
        compare(hits[2].path, "part.typ")
        compare(Workspace.search("TENSOR", "main.typ").length, 3, "case aside")
        compare(Workspace.search("nothing like it", "main.typ").length, 0)
    }
    function test_ctrl_f_takes_the_selection() {
        editor.select(at("tensor"), after("tensor"))
        settle(50)
        press(Qt.Key_F, Qt.ControlModifier)
        compare(win.panel, "search")
        const panel = win.sidePanelItem.searchPanelItem
        tryVerify(() => panel.hits.length === 3, 2000, "the selection is the query")
        keyClick(Qt.Key_Return)
        settle(200)
        cursorIs(panel.hits[0].position, "Enter goes to the first")
        win.showPanel("files")
    }
    function test_search_escape_goes_back() {
        press(Qt.Key_F, Qt.ControlModifier)
        settle(100)
        keyClick(Qt.Key_Escape)
        settle(100)
        verify(editor.editorFocused, "back to the editor")
        win.showPanel("files")
    }
    // NV-07
    function test_palette() {
        press(Qt.Key_K, Qt.ControlModifier)
        const palette = win.paletteItem
        tryVerify(() => palette.visible, 2000)
        typeRaw("Last")
        palette.refresh()
        verify(palette.results.some(r => r.group === "Headings" && r.text === "Last"), JSON.stringify(palette.results))
        const item = palette.results.find(r => r.text === "Last")
        palette.choose(item)
        settle(200)
        verify(!palette.visible)
        cursorIs(item.position, "chosen heading")
    }
    function test_palette_files_and_commands() {
        press(Qt.Key_K, Qt.ControlModifier)
        const palette = win.paletteItem
        tryVerify(() => palette.visible, 2000)
        typeRaw("part")
        palette.refresh()
        verify(palette.results.some(r => r.group === "Files" && r.text === "part.typ"))
        palette.close()
        press(Qt.Key_K, Qt.ControlModifier)
        typeRaw("next layout")
        palette.refresh()
        const cmd = palette.results.find(r => r.action === "next-layout")
        verify(cmd !== undefined)
        palette.choose(cmd)
        settle(100)
        verify(Workspace.settings.oneSide, "the command ran")
        win.menuAction("layout-split")
        focusMain()
    }
    // NV-08, NV-04
    function test_problems() {
        place(after("Alpha tensor words."))
        type(" #oops")
        tryVerify(() => Workspace.errorCount > 0, 3000)
        const d = Workspace.diagnostics.find(x => x.error)
        compare(d.path, "main.typ")
        verify(d.message.length > 0)
        editor.showProblems()
        tryVerify(() => editor.problemsPopup.visible, 2000)
        editor.problemsPopup.chosen(d.path, d.start)
        editor.problemsPopup.close()
        settle(100)
        cursorIs(d.start, "a problem jumps")
        tryVerify(() => Workspace.outline.find(e => e.text === "Intro").errors === 1, 3000,
                  "the outline marks the section: " + JSON.stringify(Workspace.outline[0]))
        compare(Workspace.outline.find(e => e.text === "Last").errors, 0, "not the others")
    }
}
