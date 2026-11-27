import QtQuick
import QtQuick.Layouts
import PeerType

// A new file, or with makeFolder a new folder, inside folder ("" for the project's top).
PDialog {
    id: dialog
    property string folder: ""
    property bool makeFolder: false
    signal created(string path)
    title: makeFolder ? "New folder" : "New file"
    subtitle: (folder !== "" ? "In " + folder + "/. " : "")
              + (makeFolder ? "Folders hold the project's files; one with nothing in it yet is not saved in git."
                            : "A Typst file, or a .bib, .csv or other text file the document reads.")
    cardWidth: 400
    // Opens for a new file or folder inside folder.
    function openIn(where, folderMode) {
        folder = where
        makeFolder = folderMode
        open()
    }
    onOpened: { name.text = ""; name.forceActiveFocus() }
    PTextField {
        id: name
        Layout.fillWidth: true
        placeholderText: dialog.makeFolder ? "figures" : "introduction.typ"
        onAccepted: create.clicked()
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        PButton { text: "Cancel"; onClicked: dialog.close() }
        PButton {
            id: create
            text: "Create"
            variant: "primary"
            onClicked: {
                const typed = name.text.trim()
                if (typed === "")
                    return
                const inside = (dialog.folder !== "" ? dialog.folder + "/" : "") + typed
                const path = dialog.makeFolder || typed.indexOf(".") >= 0 ? inside : inside + ".typ"
                if (dialog.makeFolder ? Workspace.newFolder(path) : Workspace.newFile(path)) {
                    dialog.created(path)
                    dialog.close()
                }
            }
        }
    }
}
