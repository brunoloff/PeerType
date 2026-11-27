import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// A reference (@label or #ref(<label>)): which label it names, picked from the project's, the
// text shown for it (its supplement), and the way to what it names.
ColumnLayout {
    id: card
    required property var host
    required property var reference // {range, name, nameRange, supplement, form}
    property var call: null          // the #ref call, for that form
    readonly property var entries: Workspace.outline.filter(e => e.kind === "label")
    readonly property var target: entries.find(e => e.text === reference.name) || null
    spacing: 6

    // What a label names: the heading or figure on its line.
    function contextOf(entry) {
        const same = Workspace.outline.find(e => e.kind !== "label" && e.path === entry.path && e.line === entry.line)
        return same ? same.text : entry.path + ":" + entry.line
    }
    function rename(name) {
        if (name !== "" && name !== reference.name)
            host.applyEdit({ from: reference.nameRange.start, to: reference.nameRange.end, text: name })
        host.done()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon { name: "at"; size: 15; color: Theme.muted; Layout.alignment: Qt.AlignTop; Layout.topMargin: 6 }
        PickerField {
            Layout.fillWidth: true
            current: card.reference.name
            placeholder: "label"
            options: card.entries.map(e => ({ value: e.text, title: card.contextOf(e), detail: e.path }))
            onPicked: value => card.rename(value)
            onCancelled: card.host.done()
        }
        PButton {
            Layout.alignment: Qt.AlignTop
            variant: "ghost"
            text: "Go to"
            enabled: card.target !== null
            implicitHeight: 28
            // To what the label marks, as compiled (its first text), or else its line.
            onClicked: {
                const placed = Workspace.carets.labelPlace(card.reference.name)
                const place = placed.path !== undefined ? placed : card.target
                Workspace.jumpTo(place.path, place.position)
            }
        }
    }
    UiText {
        visible: card.target === null
        text: "No label <" + card.reference.name + "> in the project."
        color: Theme.warningText
        font.pixelSize: Theme.small
    }
    SupplementField {
        Layout.fillWidth: true
        host: card.host
        reference: card.reference
        call: card.call
        label: "Shown as"
        placeholder: "the default (Section 2, Figure 1, ...)"
    }
}
