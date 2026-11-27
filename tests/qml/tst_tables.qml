import QtQuick
import QtTest
import "../../src/ui/qml/Tables.js" as Tables

// The table strip's edits, on a table read from a call as TypstEditor.inspect gives it.
TestCase {
    name: "Tables"

    // Builds the call of `text` ("table(" ... ")") from its arguments' texts: positional cells
    // and named arguments ("columns: 2"), with table.cell(...) and table.header(...) read too.
    function callOf(text) {
        const items = []
        const inner = text.slice(6, -1)
        let at = 6
        for (const part of Tables.splitTopLevel(inner)) {
            const start = text.indexOf(part, at)
            at = start + part.length
            items.push(itemOf(part, start))
        }
        return { name: "table", items }
    }
    function itemOf(part, start) {
        const named = /^([a-z-]+): (.*)$/.exec(part)
        if (named)
            return { name: named[1], range: { start, end: start + part.length },
                     value: { start: start + named[1].length + 2, end: start + part.length }, call: null }
        const call = /^(table\.\w+)\((.*?)\)(\[.*\])?$/.exec(part)
        const item = { name: null, range: { start, end: start + part.length }, value: { start, end: start + part.length }, call: null }
        if (call) {
            const open = start + call[1].length + 1
            const sub = []
            let at = open
            for (const p of Tables.splitTopLevel(call[2]).filter(p => p !== "")) {
                const s = textFor.indexOf(p, at)
                at = s + p.length
                sub.push(itemOf(p, s))
            }
            if (call[3])
                sub.push(itemOf(call[3], start + part.length - call[3].length))
            item.call = { name: call[1], items: sub }
        }
        return item
    }
    property string textFor: ""
    function model(text) {
        textFor = text
        return Tables.read(callOf(text), (a, b) => text.slice(a, b))
    }
    function rows(m) {
        const out = []
        for (const e of m.entries.filter(e => e.kind === "cell"))
            (out[e.row] = out[e.row] || []).push(Tables.cellText(e))
        return out.map(r => r.join(" "))
    }

    function test_readsAndPlaces() {
        const m = model("table(columns: 2, [a], [b], table.cell(colspan: 2)[c], [d])")
        compare(m.widths, ["auto", "auto"])
        compare(rows(m), ["[a] [b]", "table.cell(colspan: 2)[c]", "[d]"])
        compare(m.rows, 3)
        compare(Tables.widthsOf("(1fr, auto, 2cm)"), ["1fr", "auto", "2cm"])
        compare(Tables.widthsOf("3").length, 3)
    }

    function test_rows() {
        let m = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.insertRow(m, m.entries[0], true)
        Tables.place(m)
        compare(rows(m), ["[a] [b]", "[] []", "[c] [d]"])
        m = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.deleteRow(m, m.entries[2])
        Tables.place(m)
        compare(rows(m), ["[a] [b]"])
    }

    function test_columns() {
        let m = model("table(columns: (1fr, 2fr), [a], [b], [c], [d])")
        Tables.insertColumn(m, m.entries[0], true)
        Tables.place(m)
        compare(m.widths, ["1fr", "auto", "2fr"])
        compare(rows(m), ["[a] [] [b]", "[c] [] [d]"])
        m = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.deleteColumn(m, m.entries[1])
        Tables.place(m)
        compare(rows(m), ["[a]", "[c]"])
        compare(Tables.deleteColumn(model("table(columns: 1, [a])"), { col: 0 }), null)
    }

    function test_mergeAndSplit() {
        let m = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.merge(m, m.entries[0], "right")
        Tables.place(m)
        compare(rows(m), ["table.cell(colspan: 2)[a b]", "[c] [d]"])
        Tables.split(m, m.entries[0])
        Tables.place(m)
        compare(rows(m), ["[a b] []", "[c] [d]"])
        m = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.merge(m, m.entries[1], "down")
        Tables.place(m)
        compare(rows(m), ["[a] table.cell(rowspan: 2)[b d]", "[c]"])
        compare(Tables.merge(m, m.entries[1], "right"), null)
    }

    function test_headerAndWriting() {
        const text = "table(columns: 2, align: left, [a], [b], [c], [d])"
        let m = model(text)
        Tables.toggleHeader(m)
        const written = Tables.write(m, m.entries[2], "")
        compare(written.text, "table(\n  columns: 2,\n  align: left,\n  table.header([a], [b]),\n  [c], [d],\n)")
        compare(written.text.slice(written.focus, written.focus + 1), "c")
        const merged = model("table(columns: 2, [a], [b], [c], [d])")
        Tables.merge(merged, merged.entries[2], "right")
        const out = Tables.write(merged, merged.entries[2], "")
        compare(out.text.slice(out.focus, out.focus + 3), "c d")
        const second = Tables.write(model("table(columns: 2, [a], [b])"), null, "")
        compare(second.focus, second.text.length)
        const m2 = model("table(columns: 2, [a], [b])")
        const w2 = Tables.write(m2, m2.entries[1], "")
        compare(w2.text.slice(w2.focus, w2.focus + 1), "b")
        m = model("table(columns: 2, table.header([a], [b]), [c], [d])")
        verify(m.entries[0].header)
        Tables.toggleHeader(m)
        Tables.setWidths(m, ["1fr", ""])
        compare(Tables.write(m, null, "  ").text, "table(\n    columns: (1fr, auto),\n    [a], [b],\n    [c], [d],\n  )")
        compare(Tables.cellAt(model(text), text.indexOf("[c]") + 1).body, "[c]")
    }
}
