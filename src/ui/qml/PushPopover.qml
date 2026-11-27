import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import PeerType

// Hangs from the push badge: the commits the scribe is about to make, one per author, with
// messages to edit; and what the remote has that will be merged first.
T.Popup {
    id: popover
    property var stages: []
    property var messages: ({})
    width: 420
    padding: 16
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    parent: T.Overlay.overlay
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    background: Card { border.color: Theme.borderStrong }

    function refresh() {
        stages = Workspace.scribe.pushPreview()
        const given = {}
        for (const stage of stages)
            given[stage.key] = stage.message
        messages = given
        Workspace.scribe.checkRemote()
    }
    function openAt(item) {
        const point = item.mapToItem(T.Overlay.overlay, item.width, item.height)
        x = Math.max(8, point.x - width)
        y = point.y + 6
        refresh()
        open()
    }
    function openDetached() {
        x = parent.width - width - 12
        y = 50
        refresh()
        open()
    }

    contentItem: ColumnLayout {
        spacing: 10
        ColumnLayout {
            spacing: 2
            UiText { text: "Save and push to " + (Workspace.branch !== "" ? Workspace.branch : "the folder"); font.weight: Font.Medium }
            UiText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                font.pixelSize: Theme.small
                color: Theme.muted
                text: Workspace.branch === "" ? "This folder is not in a git repository: saving writes the files."
                    : popover.stages.length === 0 ? "Nothing new to push: everything is in " + Workspace.branch + "."
                    : (Workspace.scribe.isScribe ? "You are the scribe and will make these commits."
                       : Workspace.scribe.scribeName !== "" ? Workspace.scribe.scribeName + " is the scribe and will make these commits."
                       : "Nobody here can push.") + " Each is authored by the person who wrote it."
            }
        }
        Repeater {
            model: popover.stages
            delegate: Rectangle {
                id: stage
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: stageColumn.implicitHeight + 16
                radius: Theme.radius
                border.width: 1
                border.color: Theme.border
                color: Theme.surface
                ColumnLayout {
                    id: stageColumn
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 6
                    RowLayout {
                        spacing: 8
                        Rectangle { Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4; color: Theme.personColor(stage.modelData.color) }
                        UiText { text: stage.modelData.name; font.weight: Font.Medium }
                        UiText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            font.pixelSize: Theme.small
                            color: Theme.faint
                            text: stage.modelData.files + " · +" + stage.modelData.added + " −" + stage.modelData.removed
                        }
                    }
                    PTextField {
                        Layout.fillWidth: true
                        implicitHeight: 30
                        font.pixelSize: Theme.small
                        text: stage.modelData.message
                        onTextEdited: popover.messages[stage.modelData.key] = text
                    }
                }
            }
        }
        Row {
            visible: Workspace.scribe.remoteNote !== ""
            spacing: 6
            Layout.fillWidth: true
            Icon { name: "gitMerge"; size: 14; color: Theme.muted }
            UiText { text: Workspace.scribe.remoteNote; font.pixelSize: Theme.small; color: Theme.muted; width: popover.width - 52; wrapMode: Text.Wrap; elide: Text.ElideNone }
        }
        Row {
            visible: Workspace.scribe.conflictCount > 0
            spacing: 6
            Icon { name: "alertTriangle"; size: 14; color: Theme.warningText }
            UiText { text: "Resolve the conflicts first; pushing waits for them."; font.pixelSize: Theme.small; color: Theme.warningText }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 2
            spacing: 8
            PButton { text: "Save to folder only"; onClicked: { Workspace.save(); popover.close() } }
            Item { Layout.fillWidth: true }
            PButton {
                visible: popover.stages.length > 0 && Workspace.branch !== ""
                variant: "primary"
                iconName: "cloudUpload"
                text: "Push " + popover.stages.length + (popover.stages.length === 1 ? " commit" : " commits")
                enabled: Workspace.scribe.conflictCount === 0 && Workspace.scribe.scribeName !== ""
                onClicked: { Workspace.saveAndPushWith(popover.messages); popover.close() }
            }
        }
    }
}
