import QtQuick
import QtQuick.Layouts
import PeerType

// Before a project is open: the three ways in, and the projects opened lately.
Rectangle {
    id: welcome
    color: Theme.background
    signal openRequested()
    signal cloneRequested()
    signal joinRequested()

    component Action: Card {
        id: action
        property string iconName
        property string title
        property string detail
        signal pressed()
        Layout.fillWidth: true
        implicitHeight: 92
        color: hover.hovered ? Theme.hover : Theme.surface
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 2
            Icon { name: action.iconName; size: 20 }
            UiText { text: action.title; font.weight: Font.Medium; Layout.topMargin: 6 }
            UiText { text: action.detail; color: Theme.muted; font.pixelSize: Theme.small }
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: action.pressed() }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(640, parent.width - 64)
        spacing: 0
        UiText { text: "PeerType"; font.pixelSize: Theme.display; font.weight: Font.Medium }
        UiText {
            text: "Write Typst together, peer to peer. Your projects stay plain git repositories."
            color: Theme.muted
            Layout.topMargin: 4
            Layout.bottomMargin: 22
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Action { iconName: "folderOpen"; title: "Open folder"; detail: "A checkout on this computer"; onPressed: welcome.openRequested() }
            Action { iconName: "download"; title: "Clone repository"; detail: "From a URL, then open it"; onPressed: welcome.cloneRequested() }
            Action { iconName: "usersPlus"; title: "Join with a code"; detail: "Someone shared a session"; onPressed: welcome.joinRequested() }
        }
        UiText { text: "Recent"; font.weight: Font.Medium; Layout.topMargin: 24; Layout.bottomMargin: 8; visible: Workspace.recents.length > 0 }
        Card {
            visible: Workspace.recents.length > 0
            Layout.fillWidth: true
            implicitHeight: recentList.implicitHeight
            clip: true
            ColumnLayout {
                id: recentList
                width: parent.width
                spacing: 0
                Repeater {
                    model: Workspace.recents
                    delegate: Rectangle {
                        id: recent
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: 52
                        color: hover.hovered ? Theme.hover : "transparent"
                        radius: Theme.cardRadius
                        Hairline { visible: recent.index > 0; width: parent.width }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 10
                            Icon { name: "fileText"; size: 17 }
                            ColumnLayout {
                                spacing: 1
                                Layout.fillWidth: true
                                UiText { text: recent.modelData.name }
                                UiText { text: recent.modelData.shown + (recent.modelData.repository ? "" : " · not a repository"); color: Theme.faint; font.pixelSize: Theme.small; Layout.fillWidth: true }
                            }
                            Row {
                                spacing: 5
                                visible: recent.modelData.repository
                                Icon { name: "gitBranch"; size: 14; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
                                UiText { text: recent.modelData.branch + " · " + recent.modelData.detail; font.pixelSize: Theme.small; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
                            }
                            UiText { visible: !recent.modelData.repository; text: "Saves to folder only"; font.pixelSize: Theme.small; color: Theme.faint }
                            Rectangle { visible: recent.modelData.shared; Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4; color: Theme.personMid[1]; Accessible.name: "Shared" }
                        }
                        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: Workspace.openFolder(recent.modelData.path) }
                        TapHandler { acceptedButtons: Qt.RightButton; onTapped: Workspace.forgetRecent(recent.modelData.path) }
                    }
                }
            }
        }
    }
    // The version, and updates.
    UpdateStatus {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 18
        width: Math.min(640, parent.width - 64)
    }

}
