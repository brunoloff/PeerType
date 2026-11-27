import QtQuick
import QtQuick.Templates as T
import PeerType

// A button: "outline" (the default), "primary" (ink, one per view), "ghost", "danger".
T.Button {
    id: control
    property string variant: "outline"
    property string iconName: ""
    property color textColor: variant === "primary" ? Theme.surface
                              : variant === "danger" ? Theme.dangerText : Theme.ink

    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(implicitHeight, row.implicitWidth + (text !== "" ? 24 : 12))
    hoverEnabled: true
    // Clicking does not take the keyboard from the editor (Tab still reaches the button).
    focusPolicy: Qt.TabFocus
    font.family: Theme.sansFont
    font.pixelSize: Theme.body

    background: Rectangle {
        radius: Theme.radius
        color: control.variant === "primary"
               ? (control.down ? "#000000" : control.hovered ? "#33312D" : Theme.ink)
               : (control.down ? Theme.neutral : control.hovered || control.checked ? Theme.hover : "transparent")
        border.width: control.variant === "outline" || control.variant === "danger" ? 1 : 0
        border.color: Theme.borderStrong
        opacity: control.enabled ? 1 : 0.5
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            Icon {
                visible: control.iconName !== ""
                name: control.iconName
                size: 15
                color: control.textColor
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                visible: control.text !== ""
                text: control.text
                font: control.font
                color: control.textColor
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
