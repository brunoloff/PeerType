import QtQuick
import QtQuick.Layouts
import PeerType

PDialog {
    id: dialog
    title: "Clone a repository"
    subtitle: "PeerType clones it with git, using your own credentials, and opens it."
    onOpened: { error.text = ""; url.text = ""; folder.text = ""; url.forceActiveFocus() }
    UiText { text: "Repository"; color: Theme.muted }
    PTextField {
        id: url
        Layout.fillWidth: true
        mono: true
        placeholderText: "git@github.com:someone/paper.git"
        onTextChanged: if (!folder.edited) folder.text = text !== "" ? Workspace.defaultCloneFolder(text) : ""
    }
    UiText { text: "Into"; color: Theme.muted }
    PTextField {
        id: folder
        property bool edited: false
        Layout.fillWidth: true
        mono: true
        placeholderText: "~/PeerType/paper"
        onTextEdited: edited = true
    }
    UiText { id: error; visible: text !== ""; color: Theme.dangerText; font.pixelSize: Theme.small }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        Item { Layout.fillWidth: true }
        PButton { text: "Cancel"; onClicked: dialog.close() }
        PButton {
            text: "Clone"
            variant: "primary"
            iconName: "download"
            onClicked: {
                if (url.text.trim() === "" || folder.text.trim() === "")
                    return error.text = url.text.trim() === "" ? "Enter the repository's address first." : "Choose a folder for the clone."
                Workspace.cloneAndOpen(url.text.trim(), folder.text.trim())
                dialog.close()
            }
        }
    }
}
