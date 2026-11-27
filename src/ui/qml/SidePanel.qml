import QtQuick
import PeerType

// The panel beside the rail: files, outline, search, the document's style or history.
Rectangle {
    id: side
    property string panel
    property string currentFile
    required property var editor // EditorPane, for the style panel
    signal fileChosen(string path, var position)
    signal searchDismissed()
    color: Theme.background

    FilesPanel {
        anchors.fill: parent
        visible: side.panel === "files"
        currentFile: side.currentFile
        onFileChosen: path => side.fileChosen(path, undefined)
    }
    OutlinePanel {
        anchors.fill: parent
        visible: side.panel === "outline"
        onPlaceChosen: (path, position) => side.fileChosen(path, position)
    }
    function find(query) { searchPanel.find(query) }
    SearchPanel {
        id: searchPanel
        anchors.fill: parent
        visible: side.panel === "search"
        active: visible
        currentFile: side.currentFile
        onPlaceChosen: (path, position) => side.fileChosen(path, position)
        onDismissed: side.searchDismissed()
    }
    readonly property alias stylePanel: style // for the app's tests
    readonly property alias searchPanelItem: searchPanel
    StylePanel {
        id: style
        anchors.fill: parent
        visible: side.panel === "style"
        editor: side.editor
    }
    HistoryPanel {
        anchors.fill: parent
        visible: side.panel === "history"
        currentFile: side.currentFile
    }
}
