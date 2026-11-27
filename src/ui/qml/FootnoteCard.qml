import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// A footnote at its marker: its text, edited in place (Enter applies it, Esc leaves it).
RowLayout {
    id: card
    required property var host
    required property var call
    readonly property var body: call.items.find(a => a.name === null && a.kind === "content block") || null
    readonly property string written: body ? Cards.uncontent(host.textOf(body.value)) : ""
    spacing: 6
    onWrittenChanged: if (!field.activeFocus) field.text = written

    function apply() {
        if (body && field.text !== written)
            host.applyEdit({ from: body.value.start, to: body.value.end, text: Cards.content(field.text) })
        host.done()
    }

    UiText { text: "Footnote"; color: Theme.muted; font.pixelSize: Theme.small }
    PTextField {
        id: field
        objectName: "footnoteField"
        Layout.fillWidth: true
        implicitHeight: 28
        enabled: card.body !== null
        text: card.written
        placeholderText: "The footnote's text"
        Accessible.name: "Footnote text"
        Keys.onReturnPressed: card.apply()
        Keys.onEnterPressed: card.apply()
        Keys.onEscapePressed: { text = card.written; card.host.done() }
    }
}
