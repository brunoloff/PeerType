import QtQuick
import QtQuick.Templates as T
import PeerType

T.CheckBox {
    id: box
    implicitHeight: 24
    implicitWidth: indicator.width + 8 + label.implicitWidth
    spacing: 8
    indicator: Rectangle {
        width: 16; height: 16; radius: 4
        y: (box.height - height) / 2
        color: box.checked ? Theme.ink : Theme.surface
        border.width: box.checked ? 0 : 1
        border.color: Theme.borderStrong
        Icon { anchors.centerIn: parent; visible: box.checked; name: "check"; size: 12; color: Theme.surface }
    }
    contentItem: UiText { id: label; leftPadding: 24; text: box.text; verticalAlignment: Text.AlignVCenter }
}
