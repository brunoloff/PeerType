import QtQuick
import PeerType

// A row of small choices, one selected: "All", "This file", "Mine".
Row {
    id: segments
    property var options: []
    property int current: 0
    signal chosen(int index)
    spacing: 4
    Repeater {
        model: segments.options
        delegate: Rectangle {
            required property string modelData
            required property int index
            width: text.implicitWidth + 16
            height: 22
            radius: Theme.rowRadius
            color: index === segments.current ? Theme.neutral : "transparent"
            UiText { id: text; anchors.centerIn: parent; text: modelData; font.pixelSize: Theme.small; color: index === segments.current ? Theme.ink : Theme.muted }
            TapHandler { onTapped: { segments.current = index; segments.chosen(index) } }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
}
