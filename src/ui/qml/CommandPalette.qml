import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import PeerType

// Ctrl+K: headings, labels, files and commands, found by typing.
T.Popup {
    id: commandPalette
    signal fileChosen(string path, int position)
    signal command(string action)
    parent: T.Overlay.overlay
    x: (parent.width - width) / 2
    y: 80
    width: 520
    padding: 0
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    T.Overlay.modal: Rectangle { color: "#14000000" }
    background: Card { border.color: Theme.borderStrong }

    readonly property var commands: [
        { text: "Save and push", icon: "cloudUpload", action: "push", keys: "Ctrl+S" },
        { text: "Share…", icon: "share", action: "share" },
        { text: "Show history", icon: "history", action: "history", keys: "Ctrl+Shift+H" },
        { text: "Show history of this file", icon: "history", action: "historyFile" },
        { text: "Next layout: side by side, one side at a time, separate windows", icon: "files", action: "next-layout", keys: "Ctrl+\\" },
        { text: "Show the cursor on the pages", icon: "currentLocation", action: "reveal", keys: "Ctrl+Enter" },
        { text: "Toggle author colours in margin", icon: "palette", action: "margin" },
        { text: "Search the project", icon: "search", action: "search", keys: "Ctrl+F" },
        { text: "Export PDF…", icon: "fileTypePdf", action: "pdf", keys: "Ctrl+E" },
        { text: "New file", icon: "filePlus", action: "new" },
        { text: "Open project…", icon: "folderOpen", action: "open", keys: "Ctrl+O" },
        { text: "Settings", icon: "settings", action: "settings", keys: "Ctrl+," }
    ]
    property var results: []
    property int current: 0

    function refresh() {
        const q = query.text.trim().toLowerCase()
        const matches = s => q === "" || s.toLowerCase().indexOf(q) >= 0
        const out = []
        for (const e of Workspace.outline)
            if (e.kind !== "figure" && matches(e.text) && q !== "")
                out.push({ group: e.kind === "heading" ? "Headings" : "Labels", text: e.kind === "label" ? "<" + e.text + ">" : e.text,
                           icon: e.kind === "heading" ? "hash" : "tag", detail: e.path + ":" + e.line, path: e.path, position: e.position })
        for (const f of Workspace.files)
            if (matches(f) && q !== "")
                out.push({ group: "Files", text: f, icon: "fileText", detail: "", path: f, position: 0 })
        for (const c of commands)
            if (matches(c.text))
                out.push({ group: "Commands", text: c.text, icon: c.icon, detail: c.keys ?? "", action: c.action })
        results = out.slice(0, 40)
        current = 0
    }
    function choose(item) {
        close()
        if (item.action)
            command(item.action)
        else
            fileChosen(item.path, item.position)
    }
    onOpened: { query.text = ""; refresh(); query.forceActiveFocus() }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            spacing: 8
            Icon { name: "search"; size: 16; color: Theme.faint }
            T.TextField {
                id: query
                Layout.fillWidth: true
                implicitHeight: 24
                verticalAlignment: TextInput.AlignVCenter
                selectionColor: Theme.accentBg
                selectedTextColor: Theme.ink
                font.family: Theme.sansFont
                font.pixelSize: 14
                color: Theme.ink
                placeholderText: "Go to a heading, label, file or command"
                placeholderTextColor: Theme.faint
                background: null
                onTextChanged: commandPalette.refresh()
                UiText {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: query.text === ""
                    text: query.placeholderText
                    color: Theme.faint
                    font: query.font
                }
                Keys.onDownPressed: commandPalette.current = Math.min(commandPalette.results.length - 1, commandPalette.current + 1)
                Keys.onUpPressed: commandPalette.current = Math.max(0, commandPalette.current - 1)
                Keys.onReturnPressed: if (commandPalette.results.length > 0) commandPalette.choose(commandPalette.results[commandPalette.current])
            }
            UiText { text: "Ctrl+K"; font.pixelSize: Theme.caption; color: Theme.faint }
        }
        Hairline { Layout.fillWidth: true }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, 360)
            Layout.margins: 6
            clip: true
            model: commandPalette.results
            currentIndex: commandPalette.current
            section.property: "group"
            section.delegate: UiText {
                required property string section
                text: section
                font.pixelSize: Theme.caption
                color: Theme.faint
                leftPadding: 8
                topPadding: 6
                bottomPadding: 3
            }
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 30
                radius: Theme.rowRadius
                color: index === commandPalette.current ? Theme.neutral : "transparent"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 8
                    Icon { name: row.modelData.icon; size: 15; color: Theme.muted }
                    UiText { text: row.modelData.text; Layout.fillWidth: true }
                    UiText { text: row.modelData.detail; color: Theme.faint; font.pixelSize: Theme.small }
                }
                HoverHandler { onHoveredChanged: if (hovered) commandPalette.current = row.index }
                TapHandler { onTapped: commandPalette.choose(row.modelData) }
            }
        }
    }
}
