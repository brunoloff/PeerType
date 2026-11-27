import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PeerType

ApplicationWindow {
    id: window
    width: 1400
    height: 900
    minimumWidth: 960
    minimumHeight: 600
    visible: true
    title: Workspace.isOpen ? Workspace.title + " — PeerType" : "PeerType"
    color: Theme.surface
    font.family: Theme.sansFont
    font.pixelSize: Theme.body

    property string currentFile: ""
    property string panel: "files" // files, outline, search, history
    // The side panel can be put away for room: a click on its open tab hides it, any tab (or
    // anything that shows a panel) brings it back.
    property bool sidebarOpen: true

    // The cursor is shared by the source and the pages but active (blinking, typed into) on one
    // side. Each switch shows my name by it on both sides for a moment.
    property string cursorSide: "source"
    property bool nameShown: false
    function setCursorSide(side) {
        if (side === cursorSide)
            return
        cursorSide = side
        nameShown = true
        nameTimer.restart()
        if (side === "page")
            Qt.callLater(preview.revealCursor) // once the pages are laid out, if they just appeared
        else
            editor.ensureCursorVisible()
        editor.forceEditorFocus() // typing goes through the editor either way (or the lens)
        if (windows)
            (side === "page" ? pagesWindow : window).requestActivate()
    }
    function toggleCursorSide() {
        if (cursorSide === "source")
            compileIfUnused()
        setCursorSide(cursorSide === "page" ? "source" : "page")
    }
    // Ctrl+Enter from a Typst file the compiled document does not use (not the main file, not
    // included, imported or read by it): that file becomes the one compiled, so that its pages
    // are there to go to. The cursor is shown on them once they are.
    property bool revealWhenPlaced: false
    function compileIfUnused() {
        const path = currentFile
        if (!path.endsWith(".typ") || path === Workspace.mainFile || Workspace.previewing !== ""
                || Workspace.compileUses(path))
            return
        Workspace.mainFile = path
        revealWhenPlaced = true
        const notice = "Now compiling " + path + ", which the document did not use."
        Workspace.notify(notice)
        noticeTimer.notice = notice
        noticeTimer.restart()
    }
    Timer {
        id: noticeTimer
        property string notice
        interval: 4000
        onTriggered: if (Workspace.message === notice) Workspace.dismissMessage()
    }
    Connections {
        target: Workspace.carets
        function onCaretsChanged() {
            if (window.revealWhenPlaced && Workspace.carets.carets.some(c => c.mine)) {
                window.revealWhenPlaced = false
                preview.revealCursor()
            }
        }
    }
    // One side at a time: only the side where the cursor is active shows (not in History, which
    // needs both).
    readonly property bool oneSide: Workspace.settings.oneSide && !windows && panel !== "history"
    // Separate windows: the pages in a window of their own, which comes to the front when the
    // cursor goes to the pages (and the source's when it comes back).
    readonly property bool windows: Workspace.settings.pagesWindow
    Timer { id: nameTimer; interval: 2000; onTriggered: window.nameShown = false }
    onActiveChanged: if (active && windows) setCursorSide("source")
    readonly property int cursorPosition: editor.cursorPosition
    // For the app's tests (tests/app): the parts they drive and check.
    readonly property alias editorPane: editor
    readonly property alias previewPane: preview
    readonly property alias pagesWindowItem: pagesWindow
    readonly property alias paletteItem: palette
    readonly property alias sidePanelItem: sidePanel

    // Opens a file, at a position if given. A jump (outline, search, Go to) brings the place into
    // view on both sides; a click on the pages (clicked) only moves the cursor, the views
    // scrolling no more than it takes to keep it in sight, as in any editor.
    function openFile(path, position, clicked) {
        currentFile = path
        if (panel === "history")
            panel = "files"
        if (position === undefined) {
            editor.forceEditorFocus()
        } else if (clicked) {
            Qt.callLater(() => { editor.setCursor(position); editor.ensureCursorVisible() })
        } else {
            Qt.callLater(() => editor.showPosition(position))
            Qt.callLater(() => preview.showPlace(path, position)) // the pages go there too
        }
    }
    function showPanel(name) {
        panel = name
        sidebarOpen = true
    }
    function railChosen(name) {
        if (name === panel && sidebarOpen)
            sidebarOpen = false
        else
            showPanel(name)
    }
    // Ctrl+F: the search pane, its field ready; a selection on one line becomes the query.
    function find(query) {
        showPanel("search")
        const selected = editor.selectedText
        Qt.callLater(() => sidePanel.find(query !== undefined ? query
                                          : selected.indexOf("\n") < 0 && selected.indexOf("\u2029") < 0 ? selected : ""))
    }

    onPanelChanged: {
        if (panel !== "history") {
            Workspace.exitPreview()
            Workspace.history.clearSelection()
        }
    }

    Connections {
        target: Workspace
        function onOpened() {
            window.currentFile = Workspace.files.indexOf(Workspace.mainFile) >= 0
                    ? Workspace.mainFile : (Workspace.files.length > 0 ? Workspace.files[0] : "")
            window.panel = "files"
        }
        // The file being edited was deleted: the editor goes to the main file (or the first).
        function onFilesChanged() {
            if (window.currentFile !== "" && Workspace.files.indexOf(window.currentFile) < 0)
                window.currentFile = Workspace.files.indexOf(Workspace.mainFile) >= 0
                        ? Workspace.mainFile : (Workspace.files.length > 0 ? Workspace.files[0] : "")
        }
        function onJumpTo(path, position) { window.openFile(path, position) }
        function onClickedTo(path, position) { window.openFile(path, position, true) }
    }

    FolderDialog {
        id: folderDialog
        title: "Open a project folder"
        onAccepted: Workspace.openFolder(selectedFolder.toString())
    }
    FileDialog {
        id: imageDialog
        title: "Choose an image for the figure"
        nameFilters: ["Images (*.png *.jpg *.jpeg *.gif *.svg *.webp)"]
        onAccepted: {
            const path = Workspace.importImage(selectedFile)
            if (path !== "")
                editor.insertFigure(path)
        }
    }
    FileDialog {
        id: pdfDialog
        title: "Export as PDF"
        fileMode: FileDialog.SaveFile
        nameFilters: ["PDF files (*.pdf)"]
        defaultSuffix: "pdf"
        onAccepted: Workspace.exportPdf(selectedFile)
    }

    Shortcut { context: Qt.ApplicationShortcut; sequences: [StandardKey.Open]; onActivated: folderDialog.open() }
    PagesWindow {
        id: pagesWindow
        editor: editor
        visible: window.windows && Workspace.isOpen
        showToolbar: window.panel !== "history" && window.currentFile !== ""
        onFigureRequested: imageDialog.open()
        onClosed: Workspace.settings.pagesWindow = false
        onActiveChanged: if (active) window.setCursorSide("page")
    }
    FormatShortcuts {
        editor: editor
        active: Workspace.isOpen && window.panel !== "history" && window.currentFile !== ""
    }
    Shortcut { context: Qt.ApplicationShortcut; sequences: [StandardKey.ZoomIn, "Ctrl+="]; enabled: Workspace.isOpen; onActivated: window.menuAction("zoom-in") }
    Shortcut { context: Qt.ApplicationShortcut; sequences: [StandardKey.ZoomOut]; enabled: Workspace.isOpen; onActivated: window.menuAction("zoom-out") }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+0"; enabled: Workspace.isOpen; onActivated: window.menuAction("zoom-reset") }
    Shortcut { context: Qt.ApplicationShortcut; sequences: [StandardKey.Save]; enabled: Workspace.isOpen; onActivated: Workspace.saveAndPush() }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+K"; enabled: Workspace.isOpen; onActivated: palette.open() }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+E"; enabled: Workspace.isOpen; onActivated: pdfDialog.open() }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+,"; onActivated: settingsDialog.open() }
    Shortcut { context: Qt.ApplicationShortcut; sequences: [StandardKey.Find, "Ctrl+Shift+F"]; enabled: Workspace.isOpen; onActivated: window.find() }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+\\"; enabled: Workspace.isOpen; onActivated: window.menuAction("next-layout") }
    Shortcut { context: Qt.ApplicationShortcut; sequences: ["Ctrl+Return", "Ctrl+Enter"]; enabled: Workspace.isOpen; onActivated: window.toggleCursorSide() }
    Shortcut { context: Qt.ApplicationShortcut; sequence: "Ctrl+Shift+H"; enabled: Workspace.isOpen; onActivated: window.showPanel("history") }

    Welcome {
        anchors.fill: parent
        visible: !Workspace.isOpen
        onOpenRequested: folderDialog.open()
        onCloneRequested: cloneDialog.open()
        onJoinRequested: joinDialog.open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: Workspace.isOpen

        TopBar {
            id: topBar
            Layout.fillWidth: true
            currentFile: window.currentFile
            onMenuAction: action => window.menuAction(action)
            onShareRequested: shareDialog.open()
            oneSide: window.oneSide
            sidebarOpen: window.sidebarOpen
            side: window.cursorSide
            onSideSwitchRequested: window.toggleCursorSide()
            onBadgeClicked: badge => pushPopover.openAt(badge)
        }
        FormatBar {
            Layout.fillWidth: true
            visible: Workspace.isOpen && window.panel !== "history" && window.currentFile !== ""
            editor: editor
            onFigureRequested: imageDialog.open()
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rail {
                Layout.fillHeight: true
                current: window.sidebarOpen ? window.panel : ""
                onChosen: name => window.railChosen(name)
                onSettingsRequested: settingsDialog.open()
            }
            Hairline { vertical: true; Layout.fillHeight: true }

            SidePanel {
                id: sidePanel
                editor: editor
                visible: window.sidebarOpen
                Layout.fillHeight: true
                Layout.preferredWidth: window.panel === "history" || window.panel === "style" ? 264 : 212
                panel: window.panel
                currentFile: window.currentFile
                onFileChosen: (path, position) => window.openFile(path, position)
                onSearchDismissed: editor.forceEditorFocus()
            }
            Hairline { vertical: true; Layout.fillHeight: true; visible: window.sidebarOpen }

            SplitView {
                id: split
                Layout.fillHeight: true
                Layout.fillWidth: true
                orientation: Qt.Horizontal
                handle: Rectangle {
                    implicitWidth: 1
                    color: SplitHandle.hovered || SplitHandle.pressed ? Theme.borderStrong : Theme.border
                    containmentMask: Item { x: -3; width: 7; height: 100000 } // easier to grab than 1 px
                }
                Item {
                    SplitView.preferredWidth: split.width * 0.55
                    SplitView.minimumWidth: 320
                    SplitView.fillWidth: window.oneSide || window.windows
                    EditorPane {
                        id: editor
                        anchors.fill: parent
                        visible: window.panel !== "history"
                        path: window.currentFile
                        side: window.cursorSide
                        nameShown: window.nameShown
                        onToggleSideRequested: window.toggleCursorSide()
                        onSideRequested: side => window.setCursorSide(side)
                        onVerticalMove: (direction, select) => preview.motion.vertical(direction, select)
                        onHorizontalMove: (direction, select) => preview.motion.horizontal(direction, select)
                        onLineEdge: (direction, select) => preview.motion.lineEdge(direction, select)
                        onScreenMove: (direction, select) => preview.screenStep(direction, select)
                    }
                    CommitDetail {
                        anchors.fill: parent
                        visible: window.panel === "history"
                    }
                    // With one side at a time, the pages cover the editor while they are the
                    // active side; the editor stays laid out underneath, holding the keyboard.
                    Item {
                        id: pagesOver
                        anchors.fill: parent
                        z: 5
                        opacity: window.oneSide && window.cursorSide === "page" ? 1 : 0
                        visible: opacity > 0
                        Behavior on opacity { NumberAnimation { duration: 120 } }
                    }
                }
                Item {
                    id: previewBox
                    visible: !window.oneSide && !window.windows
                    SplitView.fillWidth: !window.oneSide && !window.windows
                    SplitView.minimumWidth: 300
                    PreviewPane {
                        id: preview
                        parent: window.windows ? pagesWindow.contentArea : window.oneSide ? pagesOver : previewBox
                        anchors.fill: parent
                        editor: editor
                        side: window.cursorSide
                        nameShown: window.nameShown
                        onSideRequested: side => window.setCursorSide(side)
                        onToggleSideRequested: window.toggleCursorSide()
                        onSelectUnitInSource: (path, position, unit) => {
                            if (path !== window.currentFile) {
                                window.openFile(path)
                                Qt.callLater(() => editor.selectUnitAt(position, unit))
                            } else {
                                editor.selectUnitAt(position, unit)
                            }
                        }
                        onSelectInSource: (path, anchor, position) => {
                            if (path !== window.currentFile) {
                                window.openFile(path)
                                Qt.callLater(() => editor.selectRange(anchor, position))
                            } else {
                                editor.selectRange(anchor, position)
                            }
                        }
                    }
                }
            }
        }
    }

    ShareDialog { id: shareDialog; onNetworkSettingsRequested: { close(); settingsDialog.openPage("network") } }
    PushPopover { id: pushPopover }
    SettingsDialog { id: settingsDialog }
    CommandPalette {
        id: palette
        onFileChosen: (path, position) => window.openFile(path, position)
        onCommand: action => window.menuAction(action)
    }
    CloneDialog { id: cloneDialog }
    JoinDialog { id: joinDialog }
    AboutDialog { id: aboutDialog }
    NewFileDialog { id: newFileDialog; onCreated: path => window.openFile(path) }

    function menuAction(action) {
        switch (action) {
        case "open": folderDialog.open(); break
        case "clone": cloneDialog.open(); break
        case "join": joinDialog.open(); break
        case "new": newFileDialog.open(); break
        case "push": Workspace.saveAndPush(); break
        case "pdf": pdfDialog.open(); break
        case "settings": settingsDialog.open(); break
        case "share": shareDialog.open(); break
        case "leave": Workspace.session.leave(); break
        case "history":
            window.showPanel("history")
            Qt.callLater(() => {
                const first = Workspace.history.groups[0]?.commits[0]
                if (first) { Workspace.history.select(first.hash); Workspace.previewCommit(first.hash) }
            })
            break
        case "file-menu": topBar.openMenu("file"); break
        case "historyFile": Workspace.history.file = window.currentFile; Workspace.history.filter = 1; window.showPanel("history"); break
        case "outline": window.showPanel("outline"); break
        case "search": window.find(); break
        case "files": window.showPanel("files"); break
        case "sidebar": window.sidebarOpen = !window.sidebarOpen; break
        case "palette": palette.open(); break
        case "reveal": window.setCursorSide("page"); break
        // Zooming acts on the active side: the source's font, or the pages.
        case "zoom-in": window.cursorSide === "page" ? preview.zoomBy(1) : editor.zoomBy(1); break
        case "zoom-out": window.cursorSide === "page" ? preview.zoomBy(-1) : editor.zoomBy(-1); break
        case "zoom-reset":
            if (window.cursorSide === "page")
                preview.zoom = 1
            else
                Workspace.settings.editorFontSize = 14 // the default
            break
        case "layout-split": Workspace.settings.oneSide = false; Workspace.settings.pagesWindow = false; break
        case "layout-one": Workspace.settings.oneSide = true; Workspace.settings.pagesWindow = false; break
        case "layout-windows": Workspace.settings.oneSide = false; Workspace.settings.pagesWindow = true; break
        // Ctrl+\: side by side, then one side at a time, then separate windows, and round again.
        case "next-layout":
            window.menuAction(Workspace.settings.pagesWindow ? "layout-split"
                              : Workspace.settings.oneSide ? "layout-windows" : "layout-one")
            break
        case "margin": Workspace.settings.authorMargin = !Workspace.settings.authorMargin; break
        case "about": aboutDialog.open(); break
        case "docs": Qt.openUrlExternally("https://typst.app/docs/"); break
        case "undo": editor.undo(); break
        case "redo": editor.redo(); break
        case "cut": editor.cut(); break
        case "copy": editor.copy(); break
        case "paste": editor.paste(); break
        case "find": window.find(); break
        case "quit": Qt.quit(); break
        }
    }

    // Messages from the workspace: errors opening, saving or exporting.
    Rectangle {
        visible: Workspace.message !== "" || Workspace.busyMessage !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        width: Math.min(parent.width - 48, messageText.implicitWidth + 48)
        height: messageText.implicitHeight + 20
        radius: Theme.radius
        color: Theme.ink
        z: 10
        UiText {
            id: messageText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.parent.width - 96)
            wrapMode: Text.Wrap
            text: Workspace.busyMessage !== "" ? Workspace.busyMessage : Workspace.message
            color: Theme.surface
        }
        TapHandler { onTapped: Workspace.dismissMessage() }
    }

    // For screenshots of each screen (PEERTYPE_SCREEN), once the window has its size.
    Timer {
        running: Workspace.startupScreen() !== ""
        interval: 800
        onTriggered: window.showStartupScreen()
    }
    // PEERTYPE_JOIN joins a session's code as soon as the project is open (for trying).
    Timer {
        running: Workspace.startupJoinCode() !== "" && Workspace.isOpen
        interval: 300
        onTriggered: Workspace.session.join(Workspace.startupJoinCode())
    }
    function showStartupScreen() {
        switch (Workspace.startupScreen()) {
        case "history":
            window.showPanel("history")
            Qt.callLater(() => {
                const first = Workspace.history.groups[0]?.commits[0]
                if (first) { Workspace.history.select(first.hash); Workspace.previewCommit(first.hash) }
            })
            break
        case "file-menu": topBar.openMenu("file"); break
        case "outline": window.showPanel("outline"); break
        case "search": window.find("tensor"); break
        case "conflict": window.openFile("notes.typ"); break
        case "problems": window.openFile("notes.typ"); editor.showProblems(); break
        case "share": shareDialog.open(); break
        case "push": pushPopover.openDetached(); break
        case "settings": settingsDialog.openPage("collaboration"); break
        case "palette": palette.open(); break
        case "clone": cloneDialog.open(); break
        case "join": joinDialog.open(); break
        case "about": aboutDialog.open(); break
        case "share-active": Workspace.session.start(); shareDialog.open(); break
        case "cursor":
            window.openFile("main.typ")
            Qt.callLater(() => { editor.selectText("section by", true); preview.revealCursor() })
            break
        case "select-notes":
            window.openFile("notes.typ")
            Qt.callLater(() => editor.selectText("same multi-index", false, "used heavily"))
            break
        case "selection":
            window.openFile("main.typ")
            Qt.callLater(() => editor.selectText("two papers claiming", false))
            break
        }
    }
}
