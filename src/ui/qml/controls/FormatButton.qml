import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import PeerType

// A toolbar button: an icon in a rounded square, tinted while its style is on (bold where the
// cursor is, say), faded where it does not apply. It never takes the keyboard from the text.
T.AbstractButton {
    id: control
    property string iconName
    property bool on: false
    property string tip: ""

    implicitWidth: 28
    implicitHeight: 28
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1 : 0.32
    Accessible.name: tip

    background: Rectangle {
        radius: 6
        color: control.on ? Theme.accentBg
             : control.down ? Theme.neutral
             : control.hovered ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: 90 } }
    }
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: 16
            color: control.on ? Theme.accentText : Theme.ink
        }
    }

    ToolTip.visible: hovered && tip !== ""
    ToolTip.delay: 600
    ToolTip.text: tip
}
