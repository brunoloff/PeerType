import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import PeerType

// A modal dialog: a card over a dimmed window, with a title, a close button and a body.
T.Popup {
    id: dialog
    property string title
    property string subtitle
    default property alias body: content.data
    property int cardWidth: 440

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    width: cardWidth
    padding: 0
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    T.Overlay.modal: Rectangle { color: Theme.dim }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
    background: Card {}
    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 18
            Layout.leftMargin: 20
            Layout.rightMargin: 16
            UiText { text: dialog.title; font.pixelSize: Theme.title; font.weight: Font.Medium; Layout.fillWidth: true }
            PButton { variant: "ghost"; iconName: "x"; implicitWidth: 28; onClicked: dialog.close(); Accessible.name: "Close" }
        }
        UiText {
            visible: dialog.subtitle !== ""
            text: dialog.subtitle
            color: Theme.muted
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 2
        }
        ColumnLayout {
            id: content
            Layout.fillWidth: true
            Layout.margins: 20
            Layout.topMargin: 14
            spacing: 10
        }
    }
}
