import QtQuick
import QtQuick.Layouts
import PeerType

// Starting or sharing a live session: the invite code, and who is here, how they are
// connected, and who commits.
PDialog {
    id: dialog
    signal networkSettingsRequested()
    readonly property var session: Workspace.session
    title: "Share " + Workspace.repositoryName
    subtitle: session.active ? "Anyone with this code and a clone of the repository can edit with you live."
                             : "Start a session to edit together. You'll get a code to send to the others."
    cardWidth: 460

    // "git@github.com:a/b.git" and "https://github.com/a/b" both read "github.com/a/b".
    function shortUrl(url) {
        return url.replace(/^[a-z+]+:\/\//, "").replace(/^[^@\/]+@/, "").replace(/\.git$/, "").replace(/^([^\/:]+):(?!\d)/, "$1/")
    }

    component PersonRow: RowLayout {
        id: person
        property string name
        property string detail
        property color detailColor: Theme.faint
        property int color: 0
        default property alias trailing: end.data
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.bottomMargin: 4
        spacing: 10
        Avatar { name: person.name; person: person.color; size: 28 }
        ColumnLayout {
            spacing: 1
            Layout.fillWidth: true
            UiText { text: person.name; Layout.fillWidth: true }
            UiText { text: person.detail; color: person.detailColor; font.pixelSize: Theme.small; Layout.fillWidth: true }
        }
        Row { id: end; spacing: 6 }
    }

    // Not started: one button.
    PButton {
        visible: !dialog.session.active
        text: "Start a session"
        variant: "primary"
        iconName: "share"
        onClicked: dialog.session.start()
    }

    RowLayout {
        visible: dialog.session.active
        Layout.fillWidth: true
        spacing: 8
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 32
            radius: Theme.radius
            color: Theme.neutral
            UiText {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                verticalAlignment: Text.AlignVCenter
                font.family: Theme.monoFont
                font.pixelSize: Theme.small
                text: dialog.session.inviteCode
            }
        }
        PButton { text: "Copy"; iconName: "copy"; variant: "primary"; onClicked: Workspace.copyToClipboard(dialog.session.inviteCode) }
    }
    Row {
        visible: dialog.session.active
        spacing: 4
        UiText {
            text: dialog.session.repositoryUrl !== "" ? "Repository: " + dialog.shortUrl(dialog.session.repositoryUrl) + " ·" : ""
            width: Math.min(implicitWidth, dialog.cardWidth - 230)
            font.pixelSize: Theme.small
            color: Theme.faint
        }
        UiText {
            text: "New code"
            font.pixelSize: Theme.small
            font.underline: true
            color: Theme.faint
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: dialog.session.renewCode() }
        }
        UiText { text: "(others must rejoin)"; font.pixelSize: Theme.small; color: Theme.faint }
    }

    UiText { text: "In this session"; font.weight: Font.Medium; Layout.topMargin: 8; visible: dialog.session.active }
    ColumnLayout {
        visible: dialog.session.active
        Layout.fillWidth: true
        spacing: 0
        PersonRow {
            name: Workspace.settings.shownName + " (you)"
            color: dialog.session.myColor
            detail: Workspace.settings.shownEmail + (Workspace.scribe.canPush ? " · can push" : " · can't push here")
            Badge { visible: Workspace.scribe.isScribe; text: "Scribe"; person: dialog.session.myColor }
        }
        Repeater {
            model: dialog.session.people
            delegate: ColumnLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 0
                Hairline { Layout.fillWidth: true }
                PersonRow {
                    name: modelData.name
                    color: modelData.color
                    readonly property string relation: Workspace.describeBase(modelData.base)
                    detail: relation !== "" ? relation
                          : (modelData.route === "relay" ? "Relay" : modelData.route === "direct" ? "Direct" : "Connecting")
                            + (modelData.roundTrip >= 0 ? " · " + modelData.roundTrip + " ms" : "")
                            + (modelData.editing !== "" ? " · editing " + modelData.editing : "")
                    detailColor: relation !== "" ? Theme.warningText : Theme.faint
                    Badge { visible: Workspace.scribe.scribeName === modelData.name && !Workspace.scribe.isScribe; text: "Scribe"; person: modelData.color }
                    Icon {
                        visible: !(Workspace.scribe.scribeName === modelData.name && !Workspace.scribe.isScribe)
                        name: modelData.route === "relay" ? "server" : "wifi"
                        size: 15
                        color: modelData.route === "direct" ? Theme.successText : Theme.faint
                    }
                }
            }
        }
        Hairline { Layout.fillWidth: true; visible: dialog.session.people.length === 0 }
        UiText {
            visible: dialog.session.people.length === 0
            text: dialog.session.status
            color: Theme.faint
            font.pixelSize: Theme.small
            Layout.topMargin: 8
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 8
        spacing: 8
        PButton { visible: dialog.session.active; text: "Leave session"; variant: "danger"; onClicked: dialog.session.leave() }
        Item { Layout.fillWidth: true }
        PButton { text: "Network settings"; onClicked: dialog.networkSettingsRequested() }
        PButton { text: "Done"; onClicked: dialog.close() }
    }
}
