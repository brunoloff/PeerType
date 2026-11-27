import QtQuick
import QtQuick.Layouts
import PeerType

// Searching every text file of the project, the file being edited first.
Item {
    id: panel
    property bool active: false
    property string currentFile
    property var hits: []
    signal placeChosen(string path, int position)
    // Esc in the field: back to the text.
    signal dismissed()
    onActiveChanged: if (active) field.forceActiveFocus()
    onCurrentFileChanged: if (field.text.length > 0) searchTimer.restart()
    // Ctrl+F: into the field, with its text selected to type over; a query replaces it.
    function find(query) {
        if (query !== undefined && query !== "")
            field.text = query
        field.forceActiveFocus()
        Qt.callLater(field.selectAll) // after the focus change, which places the cursor
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8
        UiText { text: "Search"; font.weight: Font.Medium }
        PTextField {
            id: field
            Layout.fillWidth: true
            implicitHeight: 28
            placeholderText: "Search the project"
            onTextChanged: searchTimer.restart()
            Keys.onReturnPressed: {
                searchTimer.stop()
                panel.hits = Workspace.search(field.text, panel.currentFile)
                if (panel.hits.length > 0)
                    panel.placeChosen(panel.hits[0].path, panel.hits[0].position)
            }
            Keys.onEscapePressed: panel.dismissed()
            Timer { id: searchTimer; interval: 150; onTriggered: panel.hits = Workspace.search(field.text, panel.currentFile) }
        }
        UiText {
            visible: field.text.length === 0
            text: "Finds text in every file of the project."
            color: Theme.faint
            font.pixelSize: Theme.small
        }
        SectionTitle {
            visible: field.text.length > 0
            text: panel.hits.length === 0 ? "No matches" : panel.hits.length + (panel.hits.length === 1 ? " match" : " matches")
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.hits
            section.property: "path"
            section.delegate: UiText {
                required property string section
                text: section === panel.currentFile ? section + "  ·  this file" : section
                font.pixelSize: Theme.small
                color: Theme.muted
                topPadding: 8
                bottomPadding: 2
            }
            delegate: Rectangle {
                id: hit
                required property var modelData
                width: ListView.view.width
                height: 26
                radius: 5
                color: hover.hovered ? Theme.hover : "transparent"
                UiText {
                    id: lineNumber
                    x: 6
                    width: 24
                    anchors.verticalCenter: parent.verticalCenter
                    font.family: Theme.monoFont
                    font.pixelSize: Theme.small
                    color: Theme.faint
                    text: hit.modelData.line
                }
                UiText {
                    anchors.left: lineNumber.right
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    font.family: Theme.monoFont
                    font.pixelSize: Theme.small
                    textFormat: Text.StyledText
                    readonly property string p: hit.modelData.preview
                    readonly property int a: hit.modelData.matchStart
                    readonly property int b: hit.modelData.matchStart + hit.modelData.matchLength
                    function escaped(s) { return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
                    text: escaped(p.substring(0, a)) + "<b>" + escaped(p.substring(a, b)) + "</b>" + escaped(p.substring(b))
                }
                HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: panel.placeChosen(hit.modelData.path, hit.modelData.position) }
            }
        }
    }
}
