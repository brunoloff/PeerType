import QtQuick
import PeerType

// A line of a diff: added lines on green, removed on red, a gap where lines were skipped.
Column {
    id: diffRow
    required property var modelData
    required property int index
    property var previous: null
    readonly property bool gap: previous !== null && modelData.kind !== "added" && previous.kind !== "added"
                                && modelData.old > 0 && previous.old > 0 && modelData.old > previous.old + 1
    Rectangle {
        visible: diffRow.gap
        width: parent.width
        height: 18
        color: Theme.background
        UiText { x: 14; anchors.verticalCenter: parent.verticalCenter; text: "⋯"; color: Theme.faint }
    }
    Rectangle {
        width: parent.width
        height: line.implicitHeight + 2
        color: diffRow.modelData.kind === "added" ? Theme.successBg
             : diffRow.modelData.kind === "removed" ? Theme.dangerBg : "transparent"
        readonly property color ink: diffRow.modelData.kind === "added" ? Theme.successText
                                   : diffRow.modelData.kind === "removed" ? Theme.dangerText : Theme.ink
        UiText {
            id: number
            width: 40
            horizontalAlignment: Text.AlignRight
            anchors.verticalCenter: parent.verticalCenter
            font.family: Theme.monoFont
            font.pixelSize: Theme.small
            color: diffRow.modelData.kind === "same" ? Theme.faint : parent.ink
            text: diffRow.modelData.kind === "removed" ? diffRow.modelData.old : diffRow.modelData.new
        }
        UiText {
            id: line
            anchors.left: number.right
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            font.family: Theme.monoFont
            font.pixelSize: Theme.small
            color: parent.ink
            elide: Text.ElideRight
            text: (diffRow.modelData.kind === "added" ? "+ " : diffRow.modelData.kind === "removed" ? "− " : "  ")
                  + diffRow.modelData.text
        }
    }
}
