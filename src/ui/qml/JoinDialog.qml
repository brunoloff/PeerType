import QtQuick
import QtQuick.Layouts
import PeerType

PDialog {
    id: dialog
    title: "Join with a code"
    subtitle: "Paste the code someone shared. PeerType clones their repository if you don't have it yet."
    onOpened: { error.text = ""; code.text = ""; folder.text = ""; code.forceActiveFocus() }
    UiText { text: "Invite code"; color: Theme.muted }
    PTextField {
        id: code
        Layout.fillWidth: true
        mono: true
        placeholderText: "peertype:…"
        onTextChanged: if (!folder.edited) folder.text = text.trim() !== "" ? Workspace.defaultCloneFolder(text.trim()) : ""
    }
    UiText { text: "Project folder"; color: Theme.muted }
    PTextField {
        id: folder
        property bool edited: false
        Layout.fillWidth: true
        mono: true
        placeholderText: "Your clone, or where to make one"
        onTextEdited: edited = true
    }
    UiText { id: error; visible: text !== ""; color: Theme.dangerText; font.pixelSize: Theme.small }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        Item { Layout.fillWidth: true }
        PButton { text: "Cancel"; onClicked: dialog.close() }
        PButton {
            text: "Join"
            variant: "primary"
            iconName: "usersPlus"
            onClicked: {
                if (code.text.trim() === "" || folder.text.trim() === "")
                    return error.text = code.text.trim() === "" ? "Paste the invite code first." : "Choose a folder for the project."
                if (Workspace.joinWithCode(code.text.trim(), folder.text.trim()))
                    dialog.close()
            }
        }
    }
}
