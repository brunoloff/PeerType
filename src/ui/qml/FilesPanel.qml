pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PeerType

// The project's files as a tree: folders (which fold away) above files, text files to edit and
// the others (images, fonts) dimmed. A folder offers a new file or folder inside it, on its row
// or its menu; the buttons at the top make them at the project's top.
Item {
    id: panel
    property string currentFile
    signal fileChosen(string path)

    // The folders folded away, by path.
    property var collapsed: []
    // The tree, made again when the files (or the folders made) change or a folder folds.
    property var rows: []
    function refresh() { rows = Workspace.fileTree(collapsed) }
    onCollapsedChanged: refresh()
    Component.onCompleted: refresh()
    Connections {
        target: Workspace
        function onFilesChanged() { panel.refresh() }
        function onOpened() { panel.collapsed = []; panel.refresh() }
    }
    function toggle(folder) {
        collapsed = collapsed.indexOf(folder) >= 0 ? collapsed.filter(f => f !== folder)
                                                    : collapsed.concat([folder])
    }
    // A new file or folder inside folder; the folder opens to show it.
    function create(folder, makeFolder) {
        collapsed = collapsed.filter(f => f !== folder)
        newFile.openIn(folder, makeFolder)
    }

    function iconFor(path) {
        if (path.endsWith(".bib")) return "book"
        if (/\.(png|jpe?g|gif|svg|webp)$/i.test(path)) return "photo"
        if (/\.(ttf|otf|woff2?)$/i.test(path)) return "typography"
        if (path.endsWith(".pdf")) return "fileTypePdf"
        return "fileText"
    }

    component FolderPlusIcon: Item {
        implicitWidth: 16
        implicitHeight: 16
        Icon { anchors.centerIn: parent; name: "folder"; size: 15; color: Theme.ink }
        Rectangle {
            x: 8; y: 8; width: 9; height: 9; radius: 4.5
            color: Theme.surface
            Icon { anchors.centerIn: parent; name: "plus"; size: 9; color: Theme.ink }
        }
    }
    // A small button on a row or the header: a new file (filePlus) or a new folder.
    component SmallButton: PButton {
        property bool folderIcon: false
        variant: "ghost"
        implicitWidth: 22
        implicitHeight: 22
        FolderPlusIcon { anchors.centerIn: parent; visible: parent.folderIcon }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 6
            Layout.bottomMargin: 4
            spacing: 2
            SectionTitle { text: "Files"; Layout.fillWidth: true }
            SmallButton { iconName: "filePlus"; onClicked: panel.create("", false); Accessible.name: "New file" }
            SmallButton { folderIcon: true; onClicked: panel.create("", true); Accessible.name: "New folder" }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 1
            model: panel.rows
            delegate: ListRow {
                id: row
                required property var modelData
                readonly property bool editable: !row.modelData.folder && Workspace.files.indexOf(row.modelData.path) >= 0
                width: ListView.view.width
                indent: 14 + row.modelData.depth * 14 // room for a folder's chevron
                text: row.modelData.name
                iconName: row.modelData.folder ? (row.modelData.open ? "folderOpen" : "folder") : panel.iconFor(row.modelData.path)
                selected: !row.modelData.folder && row.modelData.path === panel.currentFile
                dimmed: !row.modelData.folder && !row.editable
                onClicked: {
                    if (row.modelData.folder)
                        panel.toggle(row.modelData.path)
                    else if (row.editable)
                        panel.fileChosen(row.modelData.path)
                }
                onContextRequested: {
                    if (row.modelData.folder) {
                        folderMenu.path = row.modelData.path
                        folderMenu.popup()
                    } else if (row.editable) {
                        fileMenu.path = row.modelData.path
                        fileMenu.popup()
                    }
                }
                Icon {
                    visible: row.modelData.folder
                    x: 4 + row.modelData.depth * 14
                    anchors.verticalCenter: parent.verticalCenter
                    name: row.modelData.open ? "chevronDown" : "chevronRight"
                    size: 12
                    color: Theme.muted
                }
                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.modelData.folder && row.hovered
                    SmallButton { iconName: "filePlus"; onClicked: panel.create(row.modelData.path, false); Accessible.name: "New file in " + row.modelData.name }
                    SmallButton { folderIcon: true; onClicked: panel.create(row.modelData.path, true); Accessible.name: "New folder in " + row.modelData.name }
                }
                Icon {
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.modelData.path === Workspace.mainFile
                    name: "point"
                    size: 14
                    color: Theme.faint
                }
            }
        }
    }

    PMenu {
        id: fileMenu
        property string path
        PMenuItem { text: "Compile this file"; iconName: "fileText"; enabled: fileMenu.path.endsWith(".typ"); onTriggered: Workspace.mainFile = fileMenu.path }
        PMenuItem { text: "History of this file"; iconName: "history"; onTriggered: { Workspace.history.file = fileMenu.path; Workspace.history.filter = 1; window.showPanel("history") } }
        PMenuSeparator {}
        PMenuItem { text: "Delete"; iconName: "trash"; onTriggered: Workspace.removeFile(fileMenu.path) }
    }
    PMenu {
        id: folderMenu
        property string path
        PMenuItem { text: "New file here"; iconName: "filePlus"; onTriggered: panel.create(folderMenu.path, false) }
        PMenuItem { text: "New folder here"; iconName: "folder"; onTriggered: panel.create(folderMenu.path, true) }
    }
    NewFileDialog { id: newFile; onCreated: path => { if (!makeFolder) panel.fileChosen(path) } }
}
