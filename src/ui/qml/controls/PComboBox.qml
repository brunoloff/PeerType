import QtQuick
import QtQuick.Templates as T
import PeerType

T.ComboBox {
    id: combo
    implicitWidth: 170
    implicitHeight: 32
    leftPadding: 10
    font.family: Theme.sansFont
    font.pixelSize: Theme.body
    background: Rectangle { radius: Theme.radius; color: Theme.surface; border.width: 1; border.color: Theme.borderStrong }
    contentItem: UiText { text: combo.displayText; verticalAlignment: Text.AlignVCenter; rightPadding: 26 }
    indicator: Icon { x: combo.width - width - 8; anchors.verticalCenter: parent.verticalCenter; name: "chevronDown"; size: 14; color: Theme.muted }
    delegate: T.ItemDelegate {
        required property var modelData
        required property int index
        width: combo.width - 10
        implicitHeight: 28
        x: 5
        highlighted: combo.highlightedIndex === index
        background: Rectangle { radius: Theme.rowRadius; color: parent.highlighted ? Theme.neutral : "transparent" }
        contentItem: UiText { leftPadding: 6; text: modelData; verticalAlignment: Text.AlignVCenter }
    }
    popup: T.Popup {
        y: combo.height + 4
        width: combo.width
        padding: 5
        implicitHeight: list.contentHeight + 10
        background: Rectangle { color: Theme.surface; radius: Theme.menuRadius; border.width: 1; border.color: Theme.borderStrong }
        contentItem: ListView { id: list; model: combo.popup.visible ? combo.delegateModel : null; implicitHeight: contentHeight; interactive: false }
    }
}
