pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// One row of a property sheet: a parameter's name and a control fitting what it takes (a
// switch, a choice, a length and its unit, a colour, text), editing the call's argument in the
// source through the host. An empty value takes the argument out (Typst's default applies).
RowLayout {
    id: row
    required property var host // textOf(range), applyEdit(edit), done()
    required property var call
    required property string name
    property var param: null
    property var arg: null
    readonly property string control: Cards.controlFor(param)
    readonly property string valueText: arg ? host.textOf(arg.value) : ""
    readonly property string defaultText: param && param.default !== null ? param.default : ""
    spacing: 6

    // Gives the argument a value as written in Typst ("" takes it out).
    function set(value) {
        const edit = arg && arg.name === null ? Cards.setPositional(arg, value)
                                              : Cards.setArg(call, name, value, (a, b) => host.textOf({ start: a, end: b }))
        if (edit)
            host.applyEdit(edit)
        host.done()
    }

    UiText {
        Layout.preferredWidth: Math.min(92, row.width * 0.3)
        text: row.name
        color: row.arg ? Theme.ink : Theme.muted
        font.pixelSize: Theme.small
        ToolTip.visible: tip.hovered && row.param !== null && row.param.docs !== ""
        ToolTip.delay: 600
        ToolTip.text: row.param ? row.param.docs : ""
        HoverHandler { id: tip }
    }
    Loader {
        Layout.fillWidth: true
        sourceComponent: {
            switch (row.control) {
            case "bool": return boolControl
            case "enum": case "alignment": return choiceControl
            case "length": return Cards.parseLength(row.valueText) || row.valueText === "" || row.valueText === "auto" ? lengthControl : textControl
            case "color": return colorControl
            default: return textControl
            }
        }
    }
    PButton {
        visible: row.arg !== null && row.arg.name !== null
        variant: "ghost"
        iconName: "x"
        implicitWidth: 24
        implicitHeight: 24
        Accessible.name: "Use the default for " + row.name
        onClicked: row.set("")
    }

    component Field: PTextField {
        implicitHeight: 26
        Keys.onEscapePressed: row.host.done()
    }

    Component {
        id: boolControl
        PCheckBox {
            checked: row.arg ? row.valueText === "true" : row.defaultText === "true"
            text: row.arg ? "" : "(default)"
            onToggled: row.set(checked ? "true" : "false")
        }
    }
    Component {
        id: choiceControl
        PComboBox {
            readonly property var choices: Cards.choicesFor(row.param)
            implicitHeight: 26
            model: ["(default" + (row.defaultText !== "" ? ": " + Cards.unquote(row.defaultText) : "") + ")"].concat(choices.map(c => Cards.unquote(c)))
            currentIndex: row.arg ? choices.indexOf(row.valueText.trim()) + 1 : 0
            onActivated: index => row.set(index === 0 ? "" : choices[index - 1])
        }
    }
    Component {
        id: lengthControl
        RowLayout {
            readonly property var parsed: Cards.parseLength(row.valueText)
            readonly property var units: Cards.unitsFor(row.param).concat(row.param.types.includes("auto") ? ["auto"] : [])
            spacing: 4
            Field {
                id: number
                Layout.fillWidth: true
                mono: true
                text: parent.parsed ? String(parent.parsed.number) : ""
                placeholderText: Cards.unquote(row.defaultText)
                validator: DoubleValidator {}
                onAccepted: row.set(text === "" ? "" : Cards.formatLength(Number(text), unit.currentText === "auto" ? "pt" : unit.currentText))
            }
            PComboBox {
                id: unit
                implicitWidth: 64
                implicitHeight: 26
                model: parent.units
                currentIndex: Math.max(0, parent.units.indexOf(parent.parsed ? parent.parsed.unit : row.valueText === "auto" ? "auto" : "pt"))
                onActivated: index => {
                    const u = parent.units[index]
                    row.set(u === "auto" ? "auto" : number.text === "" ? "" : Cards.formatLength(Number(number.text), u))
                }
            }
        }
    }
    Component {
        id: colorControl
        RowLayout {
            spacing: 4
            Rectangle {
                implicitWidth: 26
                implicitHeight: 22
                radius: 4
                border.width: 1
                border.color: Theme.borderStrong
                color: Cards.parseColor(row.valueText) || "transparent"
                TapHandler { onTapped: { dialog.selectedColor = parent.color; dialog.open() } }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                Accessible.role: Accessible.Button
                Accessible.name: "Choose a colour for " + row.name
            }
            Field {
                Layout.fillWidth: true
                mono: true
                text: row.valueText
                placeholderText: row.defaultText
                onAccepted: row.set(text.trim())
            }
            ColorDialog {
                id: dialog
                onAccepted: row.set(Cards.formatColor(String(selectedColor).slice(0, 7)))
            }
        }
    }
    Component {
        id: textControl
        Field {
            readonly property string kind: row.control
            mono: kind === "code" || kind === "length" || kind === "int" || kind === "number"
            text: kind === "string" ? Cards.unquote(row.valueText) : kind === "content" ? Cards.uncontent(row.valueText) : row.valueText
            placeholderText: Cards.unquote(row.defaultText)
            onAccepted: {
                const t = text.trim()
                row.set(t === "" ? "" : kind === "string" ? Cards.quote(text) : kind === "content" ? Cards.content(text) : t)
            }
        }
    }
}
