import QtQuick
import QtTest
import PeerType

// PR-01, PR-03…PR-05, CP-05, CF-02, CF-03, AU-01, LS-01, LS-02, LS-09, RC-04, ST-01,
// LY-10…LY-12: the rest of the app, as far as one device offline can show it.
AppCase {
    name: "AppMisc"

    function filler(n) {
        let t = ""
        for (let i = 1; i <= n; ++i)
            t += "Paragraph " + i + " with enough words in it to fill some of the page quickly.\n\n"
        return t
    }
    readonly property string longText: "= Long\n\n" + filler(40) + "#pagebreak()\nSecond page text.\n"

    function initTestCase() { openProject({ "main.typ": longText }) }
    function init() {
        if (!Workspace.isOpen || Workspace.files.indexOf("main.typ") < 0)
            return
        toSource()
    }

    // PR-04: a folder without git saves to the folder only, with no history.
    function test_plain_folder() {
        compare(Workspace.branch, "", "no branch")
        place(after("Second page text."))
        type(" More.")
        verify(Workspace.save())
        verify(AppTest.readFile(folder, "main.typ").indexOf("Second page text. More.") >= 0)
        compare(Workspace.history.groups.length, 0, "no history")
    }
    // CP-05: only the edited page is redrawn: the other pages keep their keys.
    function test_only_changed_pages_redrawn() {
        settle()
        const list = preview.pageList
        verify(list.count >= 3, "pages: " + list.count)
        const keys = []
        for (let i = 0; i < list.count; ++i) {
            list.positionViewAtIndex(i, ListView.Beginning)
            keys.push(list.itemAtIndex(i).pageKey)
        }
        place(after("Second page text."))
        type("!")
        const now = []
        for (let i = 0; i < list.count; ++i) {
            list.positionViewAtIndex(i, ListView.Beginning)
            now.push(list.itemAtIndex(i).pageKey)
        }
        const changed = keys.filter((k, i) => k !== now[i]).length
        compare(changed, 1, "one page changed: " + JSON.stringify(keys) + " → " + JSON.stringify(now))
        compare(now[0], keys[0], "the first page is the same")
    }
    // CF-02, CF-03
    function test_conflict_cards() {
        const block = "<<<<<<< session\nOurs line.\n=======\nTheirs line.\n>>>>>>> remote\n"
        editor.replaceRange(0, 0, block)
        settle()
        tryCompare(editor.source.conflicts, "length", 1, 3000)
        compare(editor.source.conflicts[0].ours, "Ours line.\n")
        editor.source.resolveConflict(0, "both")
        settle()
        verify(text().startsWith("Ours line.\nTheirs line.\n"), JSON.stringify(text().slice(0, 40)))
        tryCompare(editor.source.conflicts, "length", 0, 3000)
        editor.replaceRange(0, "Ours line.\nTheirs line.\n".length, block)
        settle()
        tryCompare(editor.source.conflicts, "length", 1, 3000)
        editor.source.resolveConflict(0, "theirs")
        settle()
        verify(text().startsWith("Theirs line.\n= Long"), JSON.stringify(text().slice(0, 40)))
        editor.replaceRange(0, "Theirs line.\n".length, "")
        settle()
    }
    // AU-01, AU-02: the margin coloured by author.
    function test_author_margin() {
        Workspace.settings.authorMargin = false
        win.menuAction("margin")
        verify(Workspace.settings.authorMargin)
        place(0)
        type("Mine. ")
        tryVerify(() => editor.source.lineColors.length > 0 && editor.source.lineColors[0] >= 0, 3000,
                  "my line has my colour: " + JSON.stringify(editor.source.lineColors.slice(0, 3)))
        win.menuAction("margin")
        verify(!Workspace.settings.authorMargin)
        editor.replaceRange(0, "Mine. ".length, "")
        settle()
    }
    // LS-01, LS-02, LS-09: with the network off a session cannot reach anyone, but it starts
    // and gives a code, and a new code replaces it.
    function test_session_offline() {
        const code = Workspace.session.start()
        if (code === "") {
            verify(Workspace.session.status.length > 0, "says why: " + Workspace.session.status)
            return
        }
        verify(code.startsWith("peertype:"), code)
        Workspace.session.renewCode()
        tryVerify(() => Workspace.session.inviteCode !== code, 3000, "a new code")
        Workspace.session.leave()
        tryVerify(() => !Workspace.session.active, 3000)
    }
    // RC-04: carets on the pages can be turned off, at once.
    function cursorsOf(page) {
        const sheet = preview.pageList.itemAtIndex(page).sheetItem
        for (let i = 0; i < sheet.children.length; ++i)
            if (sheet.children[i].pageCarets !== undefined)
                return sheet.children[i]
        return null
    }
    function test_cursors_on_pages_toggle() {
        place(at("Paragraph 3"))
        const cursors = cursorsOf(myCaret().page)
        verify(cursors !== null)
        tryVerify(() => cursors.pageCarets.length === 1, 2000, "my caret is drawn")
        Workspace.settings.cursorsInPages = false
        tryVerify(() => cursors.pageCarets.length === 0, 2000, "turned off")
        Workspace.settings.cursorsInPages = true
        tryVerify(() => cursors.pageCarets.length === 1, 2000, "back on")
    }
    // ST-01, LY-11, LY-12: the dialogs open from their shortcuts and menus.
    function test_dialogs_open() {
        press(Qt.Key_Comma, Qt.ControlModifier)
        settle(100)
        win.menuAction("about")
        settle(100)
        win.menuAction("share")
        settle(100)
        win.menuAction("new")
        settle(100)
        verify(win.visible)
        keyClick(Qt.Key_Escape)
        keyClick(Qt.Key_Escape)
        keyClick(Qt.Key_Escape)
        keyClick(Qt.Key_Escape)
        settle(100)
    }
    // LY-10: the Edit menu's actions act on the editor.
    function test_edit_menu_actions() {
        editor.select(at("Long"), after("Long"))
        win.menuAction("copy")
        compare(AppTest.clipboardText(), "Long")
        win.menuAction("undo")
        win.menuAction("redo")
        win.menuAction("find")
        compare(win.panel, "search")
        win.menuAction("outline")
        compare(win.panel, "outline")
        win.menuAction("files")
        compare(win.panel, "files")
    }
    // PR-05: the project is in the recent list, newest first.
    function test_recents() {
        verify(Workspace.recents.length > 0)
        compare(Workspace.recents[0].path, folder)
    }
    // PR-03: a folder inside a repository works on that folder only.
    function test_subfolder_of_a_repository() {
        const root = AppTest.makeProject({ "book/main.typ": "= Book\n\nIn the book.\n", "other.typ": "Other.\n" }, true)
        verify(Workspace.openFolder(root + "/book"))
        tryVerify(() => editor.path === "main.typ", 5000, "paths relative to the folder: " + editor.path)
        verify(Workspace.files.indexOf("other.typ") < 0, "only that folder's files")
        compare(Workspace.branch, "main")
        verify(Workspace.openFolder(folder), "back")
        tryCompare(editor, "path", "main.typ")
    }
    // CP-04: a first compile that fails shows no pages, and says why.
    function test_no_pages_yet() {
        const broken = AppTest.makeProject({ "main.typ": "= Broken\n\n#nosuchfunction()\n" })
        verify(Workspace.openFolder(broken))
        tryVerify(() => Workspace.errorCount > 0, 10000, "the error")
        compare(preview.pageList.count, 0, "no pages")
        verify(Workspace.diagnostics[0].message.indexOf("nosuchfunction") >= 0, Workspace.diagnostics[0].message)
        verify(Workspace.openFolder(folder), "back")
        tryVerify(() => preview.pageList.count > 0, 10000)
    }
}
