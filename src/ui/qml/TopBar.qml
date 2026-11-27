import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType

// The bar across the top: the name and menus, where you are (repository, branch, file), the
// people in the session, Share, and the push badge.
Rectangle {
    id: bar
    property string currentFile
    signal menuAction(string action)
    signal shareRequested()
    // One side at a time: which side shows, and a button beside Share to switch.
    property bool oneSide: false
    property bool sidebarOpen: true
    property string side: "source"
    signal sideSwitchRequested()
    signal badgeClicked(Item badge)

    implicitHeight: 44
    function openMenu(name) { if (name === "file") fileButton.clicked() }
    color: Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 12
        spacing: 2

        UiText { text: "PeerType"; font.weight: Font.Medium; Layout.rightMargin: 10 }
        MenuButton { id: fileButton; text: "File"; menu: FileMenu { onAction: a => bar.menuAction(a) } }
        MenuButton { text: "Edit"; menu: EditMenu { onAction: a => bar.menuAction(a) } }
        MenuButton { text: "View"; menu: ViewMenu { sidebarOpen: bar.sidebarOpen; onAction: a => bar.menuAction(a) } }
        MenuButton { text: "Session"; menu: SessionMenu { onAction: a => bar.menuAction(a) } }
        MenuButton { text: "Help"; menu: HelpMenu { onAction: a => bar.menuAction(a) } }

        Item { Layout.fillWidth: true }

        Row {
            spacing: 8
            Layout.maximumWidth: bar.width * 0.4
            Icon { name: "gitBranch"; size: 15; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter; visible: Workspace.branch !== "" }
            UiText {
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.muted
                text: Workspace.repositoryName + (Workspace.branch !== "" ? " / " + Workspace.branch : "") + "  ›"
            }
            UiText {
                anchors.verticalCenter: parent.verticalCenter
                text: bar.currentFile
                font.weight: Font.Medium
            }
        }

        Item { Layout.fillWidth: true }

        Row {
            id: faces
            Layout.rightMargin: 8
            spacing: -6
            Repeater {
                model: Workspace.session.people
                delegate: Avatar {
                    required property var modelData
                    name: modelData.name
                    person: modelData.color
                    ringed: true
                    opacity: modelData.compatible ? 1 : 0.45
                    HoverHandler { id: faceHover }
                    ToolTip.visible: faceHover.hovered
                    ToolTip.text: modelData.name + (modelData.editing !== "" ? " · " + modelData.editing : "")
                }
            }
            Avatar {
                visible: Workspace.session.active
                name: Workspace.settings.shownName
                person: colorOfMe
                ringed: true
                property int colorOfMe: Workspace.session.myColor
            }
        }
        PButton {
            visible: bar.oneSide
            iconName: bar.side === "page" ? "code" : "fileText"
            implicitWidth: implicitHeight
            Layout.rightMargin: 4
            // The tip says what the next click does, so it hides after a click until the
            // pointer comes back.
            property bool tipShown: true
            onHoveredChanged: tipShown = true
            onClicked: {
                tipShown = false
                bar.sideSwitchRequested()
            }
            Accessible.name: bar.side === "page" ? "Show the source" : "Show the pages"
            ToolTip.visible: hovered && tipShown
            ToolTip.delay: 500
            ToolTip.text: (bar.side === "page" ? "Show the source" : "Show the pages") + " (Ctrl+Enter)"
        }
        PButton {
            text: "Share"
            iconName: Workspace.session.active ? "users" : ""
            onClicked: bar.shareRequested()
            Layout.rightMargin: 8
        }
        Badge {
            id: badge
            clickable: true
            onClicked: bar.badgeClicked(badge)
            text: Workspace.scribe.statusText
            readonly property string status: Workspace.scribe.status
            tone: status === "pushed" ? "success"
                : status === "autosaved" || status === "unpushed" ? "warning"
                : status === "failed" || status === "conflicts" ? "danger"
                : status === "pushing" ? "accent" : "neutral"
            iconName: status === "pushed" ? "cloudCheck"
                    : status === "autosaved" || status === "unpushed" ? "clock"
                    : status === "failed" ? "cloudOff"
                    : status === "conflicts" ? "alertTriangle"
                    : status === "pushing" ? "cloudUpload" : "deviceFloppy"
        }
    }
    Hairline { anchors.bottom: parent.bottom; width: parent.width }
}
