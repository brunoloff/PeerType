import QtQuick
import QtQuick.Templates as T
import PeerType

// A single-line field: hairline border, accent ring when focused.
T.TextField {
    id: field
    property bool mono: false
    implicitHeight: 32
    implicitWidth: 200
    leftPadding: 10
    rightPadding: 10
    font.family: mono ? Theme.monoFont : Theme.sansFont
    font.pixelSize: mono ? Theme.small : Theme.body
    color: Theme.ink
    placeholderTextColor: Theme.faint
    selectionColor: Theme.accentBg
    selectedTextColor: Theme.ink
    verticalAlignment: TextInput.AlignVCenter
    background: Rectangle {
        radius: Theme.radius
        color: field.readOnly ? Theme.neutral : Theme.surface
        border.width: field.activeFocus && !field.readOnly ? 2 : 1
        border.color: field.activeFocus && !field.readOnly ? Theme.accent : field.readOnly ? Theme.neutral : Theme.borderStrong
    }
    Text {
        x: field.leftPadding
        anchors.verticalCenter: parent.verticalCenter
        visible: field.text === "" && !field.activeFocus
        text: field.placeholderText
        color: field.placeholderTextColor
        font: field.font
    }
}
