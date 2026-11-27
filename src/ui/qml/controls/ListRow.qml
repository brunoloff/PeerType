import QtQuick
import PeerType

// A row in a side panel: an icon and a name, highlighted when selected.
Rectangle {
    id: row
    property string iconName: "fileText"
    property string text
    property bool selected: false
    property bool dimmed: false
    property int indent: 0
    readonly property alias hovered: hover.hovered
    signal clicked()
    signal contextRequested()
    implicitHeight: 26
    radius: Theme.rowRadius
    color: selected ? Theme.accentBg : hover.hovered ? Theme.hover : "transparent"
    Icon { id: glyph; x: 6 + row.indent; anchors.verticalCenter: parent.verticalCenter; name: row.iconName; size: 15; color: row.selected ? Theme.accentText : row.dimmed ? Theme.muted : Theme.ink }
    UiText {
        anchors.left: glyph.right
        anchors.leftMargin: 6
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        text: row.text
        color: row.selected ? Theme.accentText : row.dimmed ? Theme.muted : Theme.ink
    }
    HoverHandler { id: hover }
    TapHandler { onTapped: row.clicked() }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: row.contextRequested() }
}
