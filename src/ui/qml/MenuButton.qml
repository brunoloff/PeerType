import QtQuick
import QtQuick.Templates as T
import PeerType

// A word in the top bar that opens a menu under it.
T.AbstractButton {
    id: button
    property T.Menu menu
    implicitWidth: label.implicitWidth + 14
    implicitHeight: 26
    hoverEnabled: true
    background: Rectangle {
        radius: Theme.rowRadius
        color: button.menu && button.menu.visible ? Theme.neutral : button.hovered ? Theme.hover : "transparent"
    }
    contentItem: UiText {
        id: label
        text: button.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: button.menu && button.menu.visible ? Theme.ink : Theme.muted
    }
    onClicked: menu.popup(button, 0, button.height + 4)
}
