import QtQuick
import QtQuick.Layouts
import PeerType

// A commit in detail: who wrote it, who committed it, and its changes, line by line; or how
// the project changed since it ("Compare with now"). The preview shows the commit meanwhile.
Rectangle {
    id: detail
    color: Theme.surface
    readonly property var commit: Workspace.history.selected
    readonly property bool chosen: commit.hash !== undefined

    // A file's change in brief: lines added and removed, or for a file shown by its size
    // (added, removed, binary) what happened to it and how big it is.
    function size(bytes) {
        return bytes < 1024 ? bytes + " B"
             : bytes < 1024 * 1024 ? (bytes / 1024).toFixed(1) + " KB"
             : (bytes / 1024 / 1024).toFixed(1) + " MB"
    }
    function summary(file) {
        if (file.bytes === undefined || file.bytes < 0)
            return "+" + file.added + " −" + file.removed
        const what = file.change === "added" ? "Added" : file.change === "removed" ? "Removed" : "Changed"
        return what + " · " + size(file.bytes)
    }

    UiText {
        anchors.centerIn: parent
        visible: !detail.chosen
        text: "Choose a commit to see what it changed."
        color: Theme.faint
    }

    ColumnLayout {
        anchors.fill: parent
        visible: detail.chosen
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            Layout.topMargin: 10
            Layout.bottomMargin: 10
            spacing: 10
            Avatar { name: detail.commit.author ?? ""; person: detail.commit.color ?? 0; size: 26 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                UiText { text: detail.commit.subject ?? ""; font.weight: Font.Medium; Layout.fillWidth: true }
                UiText {
                    Layout.fillWidth: true
                    font.pixelSize: Theme.small
                    color: Theme.faint
                    text: (detail.commit.author ?? "") + (detail.commit.committer && detail.commit.committer !== detail.commit.author
                          ? ", committed by " + detail.commit.committer : "") + " · " + (detail.commit.time ?? "")
                }
            }
            PButton {
                text: detail.commit.comparing ? "Show the commit" : "Compare with now"
                onClicked: detail.commit.comparing ? Workspace.history.select(detail.commit.hash)
                                                   : Workspace.history.compareWithNow(detail.commit.hash)
            }
            PButton { text: "Restore"; iconName: "arrowBackUp"; onClicked: restoreDialog.open() }
        }
        Hairline { Layout.fillWidth: true }

        ListView {
            id: files
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: detail.commit.files ?? []
            UiText {
                anchors.centerIn: parent
                visible: detail.commit.loading === true
                text: "Reading the changes…"
                color: Theme.faint
            }
            delegate: ColumnLayout {
                id: file
                required property var modelData
                width: files.width
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    Layout.topMargin: 8
                    Layout.bottomMargin: 6
                    UiText { text: file.modelData.path; color: Theme.muted; Layout.fillWidth: true }
                    UiText { text: detail.summary(file.modelData); font.pixelSize: Theme.small; color: Theme.faint }
                }
                Hairline { Layout.fillWidth: true }
                Repeater {
                    model: file.modelData.lines
                    delegate: DiffRow { Layout.fillWidth: true; previous: index > 0 ? file.modelData.lines[index - 1] : null }
                }
            }
            footer: Item { height: 12 }
        }
        Hairline { Layout.fillWidth: true }
        Row {
            Layout.margins: 12
            Layout.topMargin: 8
            Layout.bottomMargin: 8
            spacing: 6
            Icon { name: "eye"; size: 14; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
            UiText {
                color: Theme.muted
                text: detail.commit.comparing ? "Comparing this commit with the session's text now"
                                              : "The preview shows the document at this commit"
            }
        }
    }

    PDialog {
        id: restoreDialog
        title: "Restore " + (detail.commit.short ?? "")
        subtitle: "The project's text becomes what it was at this commit. Everyone in the session sees it, and it counts as your edit, so it can be pushed or undone like any other."
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            PButton { text: "Cancel"; onClicked: restoreDialog.close() }
            PButton {
                text: "Restore"
                variant: "primary"
                onClicked: {
                    Workspace.history.restore(detail.commit.hash)
                    restoreDialog.close()
                    Workspace.history.compareWithNow(detail.commit.hash)
                }
            }
        }
    }
}
