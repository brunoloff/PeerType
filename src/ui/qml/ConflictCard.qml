import QtQuick
import QtQuick.Layouts
import PeerType

// A conflict drawn over its block in the editor: the session's version and the remote's, each
// under a header that names where it came from, and the ways to settle it. "Edit by hand"
// uncovers the block's markers to edit them as text.
Rectangle {
    id: card
    required property var modelData
    required property int index
    required property TextEdit editor
    signal resolve(int index, string choice)
    property bool editing: false

    readonly property rect startRect: editor.positionToRectangle(modelData.start)
    readonly property rect endRect: editor.positionToRectangle(Math.min(modelData.end, editor.length))
    readonly property real lineHeight: startRect.height
    visible: !editing
    x: editor.leftPadding
    y: startRect.y
    width: editor.width - editor.leftPadding - editor.rightPadding
    height: Math.max(endRect.y - startRect.y, column.implicitHeight)
    radius: Theme.radius
    color: Theme.surface
    border.width: 1
    border.color: Theme.warningBorder
    clip: true

    component Header: Rectangle {
        id: header
        property string label
        property color tint
        property color ink
        property string choice
        Layout.fillWidth: true
        implicitHeight: card.lineHeight
        color: tint
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            UiText { text: header.label; color: header.ink; font.pixelSize: Theme.small; Layout.fillWidth: true }
            UiText {
                text: "Keep this"
                color: header.ink
                font.pixelSize: Theme.small
                font.underline: true
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: card.resolve(card.index, header.choice) }
            }
        }
    }
    component Body: UiText {
        Layout.fillWidth: true
        leftPadding: 10
        rightPadding: 10
        font: card.editor.font
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        lineHeightMode: Text.FixedHeight
        lineHeight: card.lineHeight
    }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 0
        Header { label: card.modelData.oursLabel; tint: Theme.accentBg; ink: Theme.accentText; choice: "ours" }
        Body { text: card.modelData.ours.replace(/\n$/, "") }
        Header { label: card.modelData.theirsLabel; tint: Theme.remoteBg; ink: Theme.remoteText; choice: "theirs" }
        Body { text: card.modelData.theirs.replace(/\n$/, "") }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: card.lineHeight
            color: Theme.surface
            Hairline { width: parent.width }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 16
                Row {
                    spacing: 5
                    Icon { name: "stack2"; size: 14; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
                    UiText { text: "Keep both"; color: Theme.muted; font.pixelSize: Theme.small; anchors.verticalCenter: parent.verticalCenter }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: card.resolve(card.index, "both") }
                }
                Row {
                    spacing: 5
                    Icon { name: "pencil"; size: 14; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
                    UiText { text: "Edit by hand"; color: Theme.muted; font.pixelSize: Theme.small; anchors.verticalCenter: parent.verticalCenter }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: { card.editing = true; card.editor.cursorPosition = card.modelData.start; card.editor.forceActiveFocus() } }
                }
                Item { Layout.fillWidth: true }
                UiText { text: "Ln " + card.modelData.line; color: Theme.faint; font.pixelSize: Theme.small }
            }
        }
    }
}
