pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType
import "Tables.js" as Tables

// The table tool strip, while the cursor is in a table: rows and columns in or out, merged
// cells (colspan and rowspan) and split again, the header row, and each column's width. The
// table is written again one row a line, the cursor kept in its cell.
ColumnLayout {
    id: strip
    required property var host
    required property var info
    required property int cursor
    readonly property var table: info.calls.find(c => c.name === "table")
    readonly property var model: Tables.read(table, (a, b) => host.textOf({ start: a, end: b }))
    readonly property var cell: Tables.cellAt(model, cursor)
    spacing: 6

    // The leading spaces of the line the table starts on.
    function indent() {
        const start = table.range.start
        const before = host.textOf({ start: Math.max(0, start - 400), end: start })
        const line = before.slice(before.lastIndexOf("\n") + 1)
        return /^\s*/.exec(line)[0]
    }
    // Runs an edit of the table's model (op(model, cell) gives null when it does not apply).
    function run(op) {
        const m = Tables.read(table, (a, b) => host.textOf({ start: a, end: b }))
        const c = cell ? Tables.cellAt(m, cursor) : null
        if (op(m, c) === null) {
            host.done()
            return
        }
        const from = table.callee.start
        const written = Tables.write(m, c, indent())
        host.applyEdit({ from, to: table.range.end, text: written.text })
        host.setCursor(from + written.focus)
        host.done()
    }

    component Tool: PButton {
        property string tip
        variant: "ghost"
        implicitHeight: 26
        font.pixelSize: Theme.small
        ToolTip.visible: hovered && tip !== ""
        ToolTip.delay: 500
        ToolTip.text: tip
    }
    Flow {
        Layout.fillWidth: true
        spacing: 2
        Icon { name: "table"; size: 15; color: Theme.muted; height: 26; verticalAlignment: Text.AlignVCenter; width: 22 }
        Tool { text: "Row ↑"; tip: "Insert a row above"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.insertRow(m, c, false)) }
        Tool { text: "Row ↓"; tip: "Insert a row below"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.insertRow(m, c, true)) }
        Tool { text: "− Row"; tip: "Delete this row"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.deleteRow(m, c)) }
        Tool { text: "Col ←"; tip: "Insert a column to the left"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.insertColumn(m, c, false)) }
        Tool { text: "Col →"; tip: "Insert a column to the right"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.insertColumn(m, c, true)) }
        Tool { text: "− Col"; tip: "Delete this column"; enabled: strip.cell !== null && strip.model.widths.length > 1; onClicked: strip.run((m, c) => Tables.deleteColumn(m, c)) }
        Tool { text: "Merge →"; tip: "Merge with the cell to the right"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.merge(m, c, "right")) }
        Tool { text: "Merge ↓"; tip: "Merge with the cell below"; enabled: strip.cell !== null; onClicked: strip.run((m, c) => Tables.merge(m, c, "down")) }
        Tool { text: "Split"; tip: "Split the merged cell"; enabled: strip.cell !== null && (strip.cell.colspan > 1 || strip.cell.rowspan > 1); onClicked: strip.run((m, c) => Tables.split(m, c)) }
        Tool {
            text: "Header"
            tip: "The first row as the table's header, repeated on each page"
            checkable: true
            checked: strip.model.entries.some(e => e.header)
            onClicked: strip.run(m => Tables.toggleHeader(m))
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        UiText { text: "Widths"; color: Theme.muted; font.pixelSize: Theme.small; Layout.preferredWidth: 48 }
        Repeater {
            model: strip.model.widths
            delegate: PTextField {
                id: width
                required property string modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: 26
                mono: true
                text: modelData
                horizontalAlignment: TextInput.AlignHCenter
                Accessible.name: "Width of column " + (index + 1)
                Keys.onEscapePressed: strip.host.done()
                onAccepted: {
                    const widths = strip.model.widths.slice()
                    widths[index] = text
                    strip.run(m => Tables.setWidths(m, widths))
                }
            }
        }
    }
}
