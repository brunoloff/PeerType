import QtQuick
import QtQuick.Layouts
import PeerType

// This version, and the newer one if there is: "PeerType 0.1.0 · Version 0.2.0 is available
// [Update]", then the download's progress, then [Restart now]. An AppImage updates itself;
// other builds point to the release's page.
RowLayout {
    id: status
    readonly property var updater: Workspace.updater
    readonly property string phase: updater.state
    spacing: 8

    UiText {
        text: "PeerType " + status.updater.version
        color: Theme.muted
        font.pixelSize: Theme.small
    }
    UiText {
        Layout.fillWidth: true
        elide: Text.ElideRight
        color: status.phase === "failed" ? Theme.dangerText : Theme.muted
        font.pixelSize: Theme.small
        text: {
            switch (status.phase) {
            case "checking": return "· Checking for updates…"
            case "current": return "· Up to date"
            case "available": return "· Version " + status.updater.latest + " is available"
            case "downloading": return "· Downloading " + status.updater.latest + "… "
                                       + Math.round(status.updater.progress * 100) + "%"
            case "installed": return "· Version " + status.updater.latest + " is installed"
            case "failed": return "· " + status.updater.error
            default: return ""
            }
        }
    }
    Rectangle { // the download's progress
        visible: status.phase === "downloading"
        Layout.preferredWidth: 80
        Layout.preferredHeight: 4
        radius: 2
        color: Theme.neutral
        Rectangle { width: parent.width * status.updater.progress; height: parent.height; radius: 2; color: Theme.accent }
    }
    PButton {
        visible: status.phase === "available"
        variant: "primary"
        implicitHeight: 26
        text: status.updater.canInstall ? "Update" : "Download"
        onClicked: status.updater.canInstall ? status.updater.install() : Qt.openUrlExternally(status.updater.page)
    }
    PButton {
        visible: status.phase === "installed"
        variant: "primary"
        implicitHeight: 26
        text: "Restart now"
        onClicked: status.updater.restart()
    }
    PButton {
        visible: status.phase === "failed" || status.phase === "current"
        variant: "ghost"
        implicitHeight: 26
        text: status.phase === "failed" ? "Try again" : "Check again"
        onClicked: status.updater.check()
    }
}
