import QtQuick
import QtQuick.Layouts
import PeerType

// Above the editor while a merge left conflicts in the file.
Rectangle {
    id: banner
    property var conflicts: []
    signal nextRequested()
    implicitHeight: 34
    color: Theme.warningBg
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 8
        Icon { name: "alertTriangle"; size: 15; color: Theme.warningText }
        UiText {
            Layout.fillWidth: true
            font.pixelSize: Theme.small
            color: Theme.warningText
            text: (banner.conflicts.length === 1 ? "1 conflict" : banner.conflicts.length + " conflicts")
                  + " after merging. Everyone here sees it; whoever resolves it, resolves it for all."
        }
        UiText {
            text: "Next"
            font.pixelSize: Theme.small
            font.underline: true
            color: Theme.warningText
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: banner.nextRequested() }
        }
    }
}
