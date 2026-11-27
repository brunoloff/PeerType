import QtQuick
import QtQuick.Controls
import PeerType

// Under the pages: back to the cursor, and the zoom.
Row {
    id: bar
    required property var preview // PreviewPane
    spacing: 4
    PButton {
        variant: "ghost"
        iconName: "currentLocation"
        implicitWidth: 28
        enabled: bar.preview.myCarets.length > 0 && Workspace.previewing === ""
        onClicked: bar.preview.sideRequested("page")
        Accessible.name: "Show the cursor on the pages"
        ToolTip.visible: hovered
        ToolTip.delay: 500
        ToolTip.text: "Show the cursor on the pages (Ctrl+Enter)"
    }
    Rectangle { width: 1; height: 16; color: Theme.border; anchors.verticalCenter: parent.verticalCenter }
    PButton { variant: "ghost"; iconName: "minus"; implicitWidth: 28; onClicked: bar.preview.zoomBy(-1); Accessible.name: "Zoom out" }
    UiText {
        width: 48
        horizontalAlignment: Text.AlignHCenter
        anchors.verticalCenter: parent.verticalCenter
        text: Math.round(bar.preview.zoom * 100) + "%"
        color: Theme.muted
        TapHandler { onTapped: bar.preview.zoom = 1 }
    }
    PButton { variant: "ghost"; iconName: "plus"; implicitWidth: 28; onClicked: bar.preview.zoomBy(1); Accessible.name: "Zoom in" }
}
