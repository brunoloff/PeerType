import QtQuick
import QtQuick.Layouts
import PeerType

// Under the editor: errors (click for the list), compile time, and the cursor's place.
Rectangle {
    id: strip
    property var position: ({ line: 1, column: 1 })
    signal problemsRequested()
    implicitHeight: 28
    color: Theme.surface
    Hairline { width: parent.width }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 14
        Row {
            spacing: 5
            Icon {
                name: Workspace.errorCount > 0 ? "alertCircle" : "circleCheck"
                size: 14
                color: Workspace.errorCount > 0 ? Theme.dangerText : Theme.successText
                anchors.verticalCenter: parent.verticalCenter
            }
            UiText {
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: Theme.small
                color: Workspace.errorCount > 0 ? Theme.dangerText : Theme.successText
                text: Workspace.errorCount === 0 ? (Workspace.diagnostics.length > 0
                        ? Workspace.diagnostics.length + (Workspace.diagnostics.length === 1 ? " warning" : " warnings") : "No errors")
                      : Workspace.errorCount + (Workspace.errorCount === 1 ? " error" : " errors")
            }
            HoverHandler { cursorShape: Workspace.diagnostics.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
            TapHandler { enabled: Workspace.diagnostics.length > 0; onTapped: strip.problemsRequested() }
        }
        UiText {
            font.pixelSize: Theme.small
            color: Theme.muted
            text: Workspace.compileMs > 0 ? "Compiled in " + Workspace.compileMs + " ms" : Workspace.compileStatus
        }
        Item { Layout.fillWidth: true }
        UiText { font.pixelSize: Theme.small; color: Theme.muted; text: "Ln " + strip.position.line + ", Col " + strip.position.column }
    }
}
