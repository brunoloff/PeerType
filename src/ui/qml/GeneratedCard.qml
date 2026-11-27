import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// Text made by code (a #let, a loop, #context, a show rule, the outline): where it comes from,
// and the way to the source (Ctrl+Enter), where it is changed.
RowLayout {
    id: card
    required property var host
    required property var info
    readonly property string callName: info.calls.length > 0 ? info.calls[0].name : ""
    readonly property var range: callName !== "" ? info.calls[0].range : info.generated.range
    spacing: 8
    Icon { name: "code"; size: 15; color: Theme.muted; Layout.alignment: Qt.AlignTop }
    UiText {
        Layout.fillWidth: true
        text: Cards.generatedText(card.info, card.callName) + "  (line " + card.host.editor.lineOf(card.range.start) + ")"
        color: Theme.muted
        font.pixelSize: Theme.small
        wrapMode: Text.Wrap
    }
    PButton {
        variant: "ghost"
        text: "Edit in source"
        implicitHeight: 26
        Layout.alignment: Qt.AlignTop
        ToolTip.visible: hovered
        ToolTip.delay: 500
        ToolTip.text: "Ctrl+Enter"
        onClicked: card.host.toSource()
    }
}
