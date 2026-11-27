import QtQuick
import QtQuick.Layouts
import PeerType

// A heading's, figure's or equation's label: shown as a chip, edited in place. A new name adds
// the label after it; another name renames it, and every reference to it in the project with
// it; an empty one takes it away (its references then point nowhere: Typst says so).
RowLayout {
    id: chip
    required property var editor // EditorPane
    property var labelled: null  // {kind, range, label: {range, name} | null, insert}
    readonly property string current: labelled && labelled.label ? labelled.label.name : ""
    spacing: 4
    onCurrentChanged: if (!field.activeFocus) field.text = current

    // The keyboard back to the editor; the field lets go of it first (in the pages' own window
    // that is what passes keys on to the editor again).
    function done() {
        field.focus = false
        editor.forceEditorFocus()
    }
    function apply() {
        const name = field.text.trim().replace(/^<|>$/g, "")
        if (!labelled || name === current) {
            done()
            return
        }
        if (current === "")
            editor.replaceRange(labelled.insert, labelled.insert, " <" + name + ">")
        else if (name === "")
            remove()
        else
            for (const e of Workspace.renameLabel(current, name, editor.path))
                editor.replaceRange(e.start, e.end, e.text)
        done()
    }
    function remove() {
        const r = labelled.label.range
        const space = editor.textRange(r.start - 1, r.start) === " " ? 1 : 0
        editor.replaceRange(r.start - space, r.end, "")
    }

    Icon { name: "tag"; size: 14; color: chip.current !== "" ? Theme.accentText : Theme.faint }
    PTextField {
        id: field
        objectName: "labelField"
        Layout.fillWidth: true
        implicitHeight: 26
        mono: true
        text: chip.current
        placeholderText: "Add a label"
        Accessible.name: "Label"
        Keys.onReturnPressed: chip.apply()
        Keys.onEnterPressed: chip.apply()
        Keys.onEscapePressed: { text = chip.current; chip.done() }
    }
    PButton {
        visible: field.activeFocus && field.text.trim() !== chip.current
        variant: "ghost"
        text: chip.current === "" ? "Add" : field.text.trim() === "" ? "Remove" : "Rename"
        implicitHeight: 26
        onClicked: chip.apply()
    }
}
