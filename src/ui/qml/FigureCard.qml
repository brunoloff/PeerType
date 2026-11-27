import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// A figure: its image (replaced from a file, which comes into the project), the image's width,
// where the figure is placed, its kind and its label.
ColumnLayout {
    id: card
    required property var host
    required property var info
    readonly property var figure: info.calls.find(c => c.name === "figure")
    readonly property var imageArg: figure.items.find(a => a.name === null && a.call && a.call.name === "image") || null
    readonly property var image: imageArg ? imageArg.call : null
    readonly property var source: image ? image.items.find(a => a.name === null) || null : null
    readonly property var widthArg: image ? Cards.argNamed(image, "width") : null
    readonly property var widthValue: widthArg ? Cards.parseLength(host.textOf(widthArg.value)) : null
    readonly property var placements: ["none", "auto", "top", "bottom"]
    readonly property var kinds: ["auto", "image", "table", "raw"]
    spacing: 6

    function textOf(a, b) { return host.textOf({ start: a, end: b }) }
    function setArg(call, name, value) {
        const edit = Cards.setArg(call, name, value, textOf)
        if (edit)
            host.applyEdit(edit)
        host.done()
    }
    function valueOf(call, name, fallback) {
        const arg = Cards.argNamed(call, name)
        return arg ? host.textOf(arg.value).trim() : fallback
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon { name: "photo"; size: 15; color: Theme.muted }
        UiText {
            Layout.fillWidth: true
            text: card.source ? Cards.unquote(card.host.textOf(card.source.value)) : "No image in this figure"
            font.family: Theme.monoFont
            font.pixelSize: Theme.small
            color: card.source ? Theme.ink : Theme.faint
        }
        PButton {
            visible: card.source !== null
            variant: "ghost"
            text: "Replace…"
            implicitHeight: 26
            onClicked: chooser.open()
        }
    }
    RowLayout {
        visible: card.image !== null
        Layout.fillWidth: true
        spacing: 6
        UiText { text: "Width"; color: Theme.muted; font.pixelSize: Theme.small; Layout.preferredWidth: 64 }
        PSlider {
            id: slider
            Layout.fillWidth: true
            from: 10
            to: 100
            stepSize: 5
            value: card.widthValue && card.widthValue.unit === "%" ? card.widthValue.number : 100
            onMoved: card.setArg(card.image, "width", Math.round(value) + "%")
        }
        UiText {
            text: card.widthArg ? card.host.textOf(card.widthArg.value) : "auto"
            font.pixelSize: Theme.small
            color: Theme.muted
            Layout.preferredWidth: 44
        }
    }
    RowLayout {
        spacing: 6
        UiText { text: "Placed"; color: Theme.muted; font.pixelSize: Theme.small; Layout.preferredWidth: 64 }
        PComboBox {
            implicitWidth: 110
            implicitHeight: 26
            model: ["in the text", "auto", "top", "bottom"]
            currentIndex: Math.max(0, card.placements.indexOf(card.valueOf(card.figure, "placement", "none")))
            onActivated: index => card.setArg(card.figure, "placement", index === 0 ? "" : card.placements[index])
        }
        UiText { text: "Kind"; color: Theme.muted; font.pixelSize: Theme.small }
        PComboBox {
            implicitWidth: 100
            implicitHeight: 26
            model: card.kinds
            currentIndex: Math.max(0, card.kinds.indexOf(card.valueOf(card.figure, "kind", "auto")))
            onActivated: index => card.setArg(card.figure, "kind", index === 0 ? "" : card.kinds[index])
        }
    }
    LabelField {
        Layout.fillWidth: true
        editor: card.host.editor
        labelled: card.info.labelled
    }
    FileDialog {
        id: chooser
        title: "Replace the image"
        nameFilters: ["Images (*.png *.jpg *.jpeg *.gif *.svg *.webp)"]
        onAccepted: {
            const path = Workspace.importImage(selectedFile)
            if (path !== "" && card.source)
                card.host.applyEdit({ from: card.source.value.start, to: card.source.value.end, text: Cards.quote(path) })
        }
    }
}
