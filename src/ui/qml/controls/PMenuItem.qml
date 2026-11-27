import QtQuick
import QtQuick.Templates as T
import PeerType

// A menu row: icon, label, and the shortcut (or a chevron for a submenu) on the right. A radio
// row (one of a group of choices) shows a dot in place of the icon, filled when it is chosen.
T.MenuItem {
    id: item
    // A submenu's row is made by the menu, so it picks its own icon.
    property string iconName: subMenu !== null ? "history" : ""
    property string shortcutText: ""
    property bool radio: false
    // Wide enough for the label and the shortcut side by side, with room between.
    implicitWidth: Math.max(230, 31 + label.implicitWidth + 28 + shortcut.implicitWidth + 8)
    implicitHeight: 30
    padding: 0
    hoverEnabled: true
    font.family: Theme.sansFont
    font.pixelSize: Theme.body
    background: Rectangle {
        radius: Theme.rowRadius
        color: item.highlighted ? Theme.neutral : "transparent"
    }
    contentItem: Item {
        Icon { id: glyph; x: 8; anchors.verticalCenter: parent.verticalCenter; visible: !item.radio; name: item.iconName; size: 15; color: item.enabled ? Theme.ink : Theme.faint }
        Rectangle {
            visible: item.radio
            x: 9
            anchors.verticalCenter: parent.verticalCenter
            width: 13
            height: 13
            radius: 6.5
            color: Theme.surface
            border.width: 1
            border.color: item.checked ? Theme.ink : Theme.borderStrong
            Rectangle {
                visible: item.checked
                anchors.centerIn: parent
                width: 7
                height: 7
                radius: 3.5
                color: Theme.ink
            }
        }
        UiText {
            id: label
            // After the icon or the radio dot, or at the left edge without either; never under
            // the shortcut (it shortens instead, should the menu be narrower than its rows).
            x: item.iconName !== "" || item.radio ? 31 : 8
            width: Math.min(implicitWidth, parent.width - x - (shortcut.text !== "" ? shortcut.implicitWidth + 24 : 8))
            elide: Text.ElideRight
            font.pixelSize: item.font.pixelSize
            font.weight: item.font.weight
            anchors.verticalCenter: parent.verticalCenter
            text: item.text
            color: item.enabled ? Theme.ink : Theme.faint
        }
        UiText {
            id: shortcut
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: item.subMenu === null
            text: item.shortcutText
            color: Theme.faint
        }
        Icon { anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter; visible: item.subMenu !== null; name: "chevronRight"; size: 14; color: Theme.faint }
    }
}
