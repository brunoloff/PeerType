import QtQuick
import QtQuick.Layouts
import PeerType

// The document's headings, figures and labels, who is in which section, and where the errors
// are; with a project-wide search at the top.
Item {
    id: panel
    signal placeChosen(string path, int position)
    property string query: ""

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            UiText { text: "Outline"; font.weight: Font.Medium; Layout.fillWidth: true }
            PButton {
                variant: "ghost"; iconName: "adjustmentsHorizontal"; implicitWidth: 24; implicitHeight: 24
                checked: showLabels
                onClicked: showLabels = !showLabels
                Accessible.name: "Show labels"
                property bool showLabels: false
                id: labelsToggle
            }
        }
        PTextField {
            Layout.fillWidth: true
            implicitHeight: 28
            placeholderText: "Search the project"
            onAccepted: window.searchFor(text)
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 1
            model: Workspace.outline.filter(e => e.kind !== "label" || labelsToggle.showLabels)
            // The heading the cursor is under, in the file being edited.
            readonly property int hereIndex: {
                let found = -1
                for (let i = 0; i < model.length; ++i)
                    if (model[i].kind === "heading" && model[i].path === window.currentFile && model[i].position <= window.cursorPosition)
                        found = i
                return found
            }
            delegate: Rectangle {
                id: row
                required property var modelData
                width: ListView.view.width
                height: 26
                radius: 5
                required property int index
                readonly property bool here: index === ListView.view.hereIndex
                color: here ? Theme.accentBg : hover.hovered ? Theme.hover : "transparent"
                Row {
                    x: 4 + (row.modelData.kind === "heading" ? (row.modelData.level - 1) * 12 : 12)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Icon {
                        visible: row.modelData.kind !== "heading"
                        name: row.modelData.kind === "figure" ? "photo" : "tag"
                        size: 14
                        color: Theme.muted
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    UiText {
                        text: row.modelData.text
                        color: row.here ? Theme.accentText
                             : row.modelData.kind === "heading" && row.modelData.level === 1 ? Theme.ink : Theme.muted
                        width: Math.min(implicitWidth, row.width - parent.x - trailing.width - 16)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Row {
                    id: trailing
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Repeater {
                        model: row.modelData.people
                        delegate: Rectangle { required property int modelData; width: 7; height: 7; radius: 3.5; color: Theme.personColor(modelData); anchors.verticalCenter: parent.verticalCenter }
                    }
                    Row {
                        visible: row.modelData.errors > 0
                        spacing: 3
                        Icon { name: "alertCircle"; size: 13; color: Theme.dangerText }
                        UiText { text: row.modelData.errors; font.pixelSize: Theme.small; color: Theme.dangerText }
                    }
                }
                HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: panel.placeChosen(row.modelData.path, row.modelData.position) }
            }
        }
        UiText {
            visible: Workspace.outline.length === 0
            text: "Headings appear here as you write them (= Heading)."
            color: Theme.faint
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
}
