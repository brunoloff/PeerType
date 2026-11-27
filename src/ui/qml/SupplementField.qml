import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// The supplement of a reference or citation: in @name[...]'s brackets, or a call's supplement
// argument. Enter applies it; empty takes it away.
RowLayout {
    id: row
    required property var host
    required property var reference
    property var call: null
    property string label: "Supplement"
    property string placeholder: ""
    readonly property string written: {
        const s = reference.supplement
        if (!s)
            return ""
        const text = host.textOf(s)
        return reference.form === "at" ? text : Cards.uncontent(text)
    }
    spacing: 6
    onWrittenChanged: if (!field.activeFocus) field.text = written

    function apply() {
        const text = field.text.trim()
        const r = reference
        if (text === written) {
            host.done()
            return
        }
        if (r.form !== "at" && call) {
            const edit = Cards.setArg(call, "supplement", text === "" ? "" : Cards.content(text), (a, b) => host.textOf({ start: a, end: b }))
            if (edit)
                host.applyEdit(edit)
        } else if (r.supplement)
            host.applyEdit(text === "" ? { from: r.nameRange.end, to: r.range.end, text: "" }
                                       : { from: r.supplement.start, to: r.supplement.end, text })
        else
            host.applyEdit({ from: r.range.end, to: r.range.end, text: "[" + text + "]" })
        host.done()
    }

    UiText { text: row.label; color: Theme.muted; font.pixelSize: Theme.small; Layout.preferredWidth: 64 }
    PTextField {
        id: field
        Layout.fillWidth: true
        implicitHeight: 26
        text: row.written
        placeholderText: row.placeholder
        Keys.onReturnPressed: row.apply()
        Keys.onEnterPressed: row.apply()
        Keys.onEscapePressed: { text = row.written; row.host.done() }
    }
}
