pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// The property sheet of a call or set rule: its name, a summary of its arguments while folded,
// and unfolded a row for each argument it has (ParamEditor) and a choice of those it could have.
ColumnLayout {
    id: sheet
    required property var host // textOf(range), applyEdit(edit), done()
    required property var call
    property bool expanded: false
    property bool foldable: true
    readonly property var rows: Cards.rowsOf(call)
    readonly property var more: Cards.addable(call)
    spacing: 4

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        Icon { name: sheet.call.set ? "palette" : "adjustmentsHorizontal"; size: 15; color: Theme.muted }
        UiText {
            text: (sheet.call.set ? "set " : "") + sheet.call.name
            font.family: Theme.monoFont
            font.pixelSize: Theme.small
            color: Theme.syntaxFunction
        }
        UiText {
            Layout.fillWidth: true
            visible: !sheet.expanded
            text: Cards.summary(sheet.call, (a, b) => sheet.host.textOf({ start: a, end: b }))
            color: Theme.muted
            font.pixelSize: Theme.small
        }
        Item { Layout.fillWidth: true; visible: sheet.expanded }
        PButton {
            visible: sheet.foldable
            variant: "ghost"
            iconName: sheet.expanded ? "chevronUp" : "chevronDown"
            implicitWidth: 24
            implicitHeight: 24
            Accessible.name: sheet.expanded ? "Fold the properties" : "Show the properties"
            onClicked: sheet.expanded = !sheet.expanded
        }
    }
    Repeater {
        model: sheet.expanded ? sheet.rows : []
        delegate: ParamEditor {
            required property var modelData
            Layout.fillWidth: true
            host: sheet.host
            call: sheet.call
            name: modelData.name
            param: modelData.param
            arg: modelData.arg
        }
    }
    UiText {
        visible: sheet.expanded && sheet.rows.length === 0 && sheet.more.length === 0
        text: sheet.call.params ? "Nothing to set." : "A function of this document: its arguments are edited in the source."
        color: Theme.faint
        font.pixelSize: Theme.small
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
    // A parameter not given yet: chosen, it gets a row of its own (with its default to start).
    RowLayout {
        visible: sheet.expanded && sheet.more.length > 0
        Layout.fillWidth: true
        spacing: 6
        Icon { name: "plus"; size: 13; color: Theme.faint }
        PComboBox {
            Layout.fillWidth: true
            implicitHeight: 26
            displayText: "Add a property…"
            model: sheet.more.map(p => p.name)
            onActivated: index => {
                const p = sheet.more[index]
                const edit = Cards.setArg(sheet.call, p.name, Cards.startValue(p), (a, b) => sheet.host.textOf({ start: a, end: b }))
                if (edit)
                    sheet.host.applyEdit(edit)
                sheet.host.done()
            }
        }
    }
}
