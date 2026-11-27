import QtQuick
import QtQuick.Layouts
import PeerType

// One commit in the history: its author's dot (or a merge icon), what it did, and its hash.
Rectangle {
    id: row
    required property var modelData
    readonly property bool selected: Workspace.history.selected.hash === modelData.hash
    implicitHeight: content.implicitHeight + 10
    radius: Theme.rowRadius
    color: selected ? Theme.accentBg : hover.hovered ? Theme.hover : "transparent"

    RowLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 5
        anchors.leftMargin: 6
        spacing: 7
        Item {
            Layout.preferredWidth: 14
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 2
            implicitHeight: 14
            Rectangle {
                visible: !row.modelData.merge
                anchors.centerIn: parent
                width: 8; height: 8; radius: 4
                color: Theme.personColor(row.modelData.color)
            }
            Icon { visible: row.modelData.merge; anchors.centerIn: parent; name: "gitMerge"; size: 14; color: row.selected ? Theme.accentText : Theme.muted }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            UiText {
                Layout.fillWidth: true
                text: row.modelData.merge ? row.modelData.subject : row.modelData.author + " · " + row.modelData.subject
                color: row.selected ? Theme.accentText : Theme.ink
            }
            UiText {
                Layout.fillWidth: true
                font.pixelSize: Theme.caption
                color: row.selected ? Theme.accentText : Theme.faint
                text: row.modelData.short + " · "
                      + (row.modelData.merge ? "scribe " + row.modelData.committer
                         : !row.modelData.byScribe ? "pushed with git"
                         : "+" + row.modelData.added + " −" + row.modelData.removed)
            }
        }
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler {
        onTapped: {
            Workspace.history.select(row.modelData.hash)
            Workspace.previewCommit(row.modelData.hash)
        }
    }
}
