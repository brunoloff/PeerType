import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import PeerType

// The compile's errors and warnings, over the status strip.
T.Popup {
    id: popup
    signal chosen(string path, int position)
    padding: 6
    implicitHeight: Math.min(320, list.contentHeight + 12)
    background: Rectangle { color: Theme.surface; radius: Theme.menuRadius; border.width: 1; border.color: Theme.borderStrong }
    contentItem: ListView {
        id: list
        clip: true
        model: Workspace.diagnostics
        delegate: Rectangle {
            id: row
            required property var modelData
            width: ListView.view.width
            height: column.implicitHeight + 10
            radius: Theme.rowRadius
            color: hover.hovered ? Theme.hover : "transparent"
            ColumnLayout {
                id: column
                x: 8
                width: parent.width - 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                RowLayout {
                    spacing: 6
                    Icon { name: row.modelData.error ? "alertCircle" : "alertTriangle"; size: 14; color: row.modelData.error ? Theme.dangerText : Theme.warningText }
                    UiText { text: row.modelData.message; Layout.fillWidth: true; wrapMode: Text.Wrap; elide: Text.ElideNone }
                    UiText { text: row.modelData.path !== "" ? row.modelData.path + ":" + row.modelData.line : ""; color: Theme.faint; font.pixelSize: Theme.small }
                }
                UiText {
                    visible: row.modelData.hints !== ""
                    text: "Hint: " + row.modelData.hints
                    color: Theme.muted
                    font.pixelSize: Theme.small
                    wrapMode: Text.Wrap
                    elide: Text.ElideNone
                    Layout.fillWidth: true
                    Layout.leftMargin: 20
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler {
                onTapped: {
                    if (row.modelData.path !== "")
                        popup.chosen(row.modelData.path, row.modelData.start)
                    popup.close()
                }
            }
        }
    }
}
