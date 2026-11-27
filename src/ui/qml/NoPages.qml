import QtQuick
import PeerType

// No pages: why, and with an error, which one and where (a click goes there).
Column {
    id: why
    readonly property var firstError: Workspace.diagnostics.find(d => d.error)
    spacing: 6
    UiText {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: why.firstError ? Workspace.mainFile + " has an error, so there are no pages yet:" : "No pages yet."
        color: Theme.muted
        wrapMode: Text.Wrap
    }
    UiText {
        visible: why.firstError !== undefined
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: why.firstError ? why.firstError.message : ""
        color: Theme.dangerText
        wrapMode: Text.Wrap
    }
    PButton {
        visible: why.firstError !== undefined && why.firstError.path !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        variant: "ghost"
        iconName: "alertCircle"
        text: why.firstError ? why.firstError.path + ", line " + why.firstError.line : ""
        onClicked: Workspace.jumpTo(why.firstError.path, why.firstError.start)
    }
}
