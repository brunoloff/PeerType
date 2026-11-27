import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// A citation (@key or #cite(<key>)): its entry, searched in the project's .bib files by key,
// title or author, the page (its supplement) and its form (prose, author, year, ...).
ColumnLayout {
    id: card
    required property var host
    required property var reference // {range, name, nameRange, supplement, form}
    property var entries: []        // Workspace.bibEntries()
    readonly property var call: host.info.calls.find(c => c.name === "cite") || null
    readonly property var forms: ["normal", "prose", "full", "author", "year"]
    readonly property var entry: entries.find(e => e.key === reference.name) || null
    readonly property string form: call && Cards.argNamed(call, "form") ? Cards.unquote(host.textOf(Cards.argNamed(call, "form").value)) : "normal"
    spacing: 6

    function setKey(key) {
        if (key !== "" && key !== reference.name)
            host.applyEdit({ from: reference.nameRange.start, to: reference.nameRange.end, text: key })
        host.done()
    }
    // Another form: a call's argument, or @key written again as a call that has it.
    function setForm(form) {
        const value = form === "normal" ? "" : Cards.quote(form)
        if (call) {
            const edit = Cards.setArg(call, "form", value, (a, b) => host.textOf({ start: a, end: b }))
            if (edit)
                host.applyEdit(edit)
        } else if (value !== "") {
            const s = reference.supplement ? ", supplement: [" + host.textOf(reference.supplement) + "]" : ""
            host.applyEdit({ from: reference.range.start, to: reference.range.end,
                             text: "#cite(<" + reference.name + ">" + s + ", form: " + value + ")" })
        }
        host.done()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon { name: "book"; size: 15; color: Theme.muted; Layout.alignment: Qt.AlignTop; Layout.topMargin: 6 }
        PickerField {
            Layout.fillWidth: true
            current: card.reference.name
            placeholder: "key"
            options: card.entries.map(e => ({ value: e.key, title: e.title, detail: [e.author.split(" and ")[0], e.year].filter(x => x).join(", ") }))
            onPicked: value => card.setKey(value)
            onCancelled: card.host.done()
        }
    }
    UiText {
        Layout.fillWidth: true
        text: card.entry ? card.entry.title + (card.entry.author ? " — " + card.entry.author : "") + (card.entry.year ? " (" + card.entry.year + ")" : "")
                         : "No entry “" + card.reference.name + "” in the project's .bib files."
        color: card.entry ? Theme.muted : Theme.warningText
        font.pixelSize: Theme.small
        wrapMode: Text.Wrap
        maximumLineCount: 2
    }
    SupplementField {
        Layout.fillWidth: true
        host: card.host
        reference: card.reference
        call: card.call
        label: "Page"
        placeholder: "p. 7"
    }
    RowLayout {
        spacing: 6
        UiText { text: "Form"; color: Theme.muted; font.pixelSize: Theme.small; Layout.preferredWidth: 64 }
        PComboBox {
            implicitHeight: 26
            model: card.forms
            currentIndex: Math.max(0, card.forms.indexOf(card.form))
            onActivated: index => card.setForm(card.forms[index])
        }
    }
}
