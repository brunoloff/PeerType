.pragma library

// The table tool strip's edits: a #table(...) call read into a grid of cells, changed (rows,
// columns, merged cells, the header row, column widths) and written again, one row a line.
// Calls and ranges are as TypstEditor.inspect gives them (UTF-16 positions).

// Reads a table call: {named: [[name, text]], widths: [text], headerNamed, entries}. Each entry
// is a cell {kind: "cell", body, named, colspan, rowspan, header, start, end} or something
// else kept as it is ({kind: "other", text}); cells get their row and col by place().
function read(table, textOf) {
    const t = r => textOf(r.start, r.end)
    const model = { named: [], widths: ["auto"], headerNamed: [], entries: [] }
    for (const a of table.items) {
        if (a.name === "columns")
            model.widths = widthsOf(t(a.value))
        else if (a.name !== null)
            model.named.push([a.name, t(a.value)])
        else if (a.call && a.call.name === "table.header") {
            model.headerNamed = a.call.items.filter(i => i.name !== null).map(i => [i.name, t(i.value)])
            for (const i of a.call.items.filter(i => i.name === null))
                model.entries.push(entryOf(i, true, t))
        } else
            model.entries.push(entryOf(a, false, t))
    }
    place(model)
    return model
}

// The columns argument as a list of widths: 3 is three auto columns.
function widthsOf(text) {
    const t = text.trim()
    if (/^\d+$/.test(t))
        return Array(Math.max(1, Number(t))).fill("auto")
    if (!t.startsWith("("))
        return [t]
    return splitTopLevel(t.slice(1, -1)).filter(w => w !== "")
}

// Splits at the commas outside brackets and strings.
function splitTopLevel(text) {
    const parts = []
    let depth = 0, from = 0, quoted = false
    for (let i = 0; i < text.length; ++i) {
        const c = text[i]
        if (c === "\"" && text[i - 1] !== "\\")
            quoted = !quoted
        else if (!quoted && "([{".includes(c))
            ++depth
        else if (!quoted && ")]}".includes(c))
            --depth
        else if (!quoted && depth === 0 && c === ",") {
            parts.push(text.slice(from, i).trim())
            from = i + 1
        }
    }
    parts.push(text.slice(from).trim())
    return parts
}

function entryOf(arg, header, t) {
    const call = arg.call
    if (call && call.name === "table.cell") {
        const named = call.items.filter(i => i.name !== null).map(i => [i.name, t(i.value)])
        const body = call.items.filter(i => i.name === null).map(i => t(i.value)).join("")
        const span = n => Number((named.find(x => x[0] === n) || [n, "1"])[1]) || 1
        return { kind: "cell", body: body || "[]", named: named.filter(x => x[0] !== "colspan" && x[0] !== "rowspan"),
                 colspan: span("colspan"), rowspan: span("rowspan"), header, start: arg.range.start, end: arg.range.end }
    }
    if (call && call.name.startsWith("table."))
        return { kind: "other", text: t(arg.range), header, start: arg.range.start, end: arg.range.end }
    return { kind: "cell", body: t(arg.range), named: [], colspan: 1, rowspan: 1, header,
             start: arg.range.start, end: arg.range.end }
}

// Gives each cell its row and column, as Typst lays them out: each in the next free place
// where it fits, spans taking the places they cover.
function place(model) {
    const columns = model.widths.length
    const taken = []
    const busy = (r, c) => taken[r] !== undefined && taken[r][c] === true
    let r = 0, c = 0
    for (const e of model.entries.filter(e => e.kind === "cell")) {
        const span = Math.min(e.colspan, columns)
        while (busy(r, c) || (c + span > columns && c > 0) || [...Array(span).keys()].some(k => busy(r, c + k))) {
            if (++c >= columns) { c = 0; ++r }
        }
        e.row = r
        e.col = c
        for (let dr = 0; dr < e.rowspan; ++dr)
            for (let dc = 0; dc < span; ++dc)
                (taken[r + dr] = taken[r + dr] || [])[c + dc] = true
        c += span
        if (c >= columns) { c = 0; ++r }
    }
    model.rows = Math.max(r + (c > 0 ? 1 : 0), ...model.entries.filter(e => e.kind === "cell").map(e => e.row + e.rowspan))
}

// The cell a position is in, or null.
function cellAt(model, position) {
    return model.entries.find(e => e.kind === "cell" && e.start <= position && position <= e.end) || null
}

function cells(model) { return model.entries.filter(e => e.kind === "cell") }
function emptyCell(header) { return { kind: "cell", body: "[]", named: [], colspan: 1, rowspan: 1, header } }
function covers(e, r, c) { return e.row <= r && r < e.row + e.rowspan && e.col <= c && c < e.col + e.colspan }

// Puts a cell into row r just after the cells of that row left of column c.
function insertAt(model, r, c, cell) {
    const all = model.entries
    let index = -1
    for (let i = 0; i < all.length; ++i) {
        const e = all[i]
        if (e.kind === "cell" && (e.row < r || (e.row === r && e.col <= c)))
            index = i
    }
    all.splice(index + 1, 0, cell)
}

function insertRow(model, cell, below) {
    const at = below ? cell.row + cell.rowspan - 1 : cell.row - 1
    const header = cells(model).some(e => e.header && e.row === at + 1) && !below
    for (let c = model.widths.length - 1; c >= 0; --c)
        insertAt(model, at, model.widths.length, emptyCell(header))
    return model
}

function deleteRow(model, cell) {
    const r = cell.row
    model.entries = model.entries.filter(e => !(e.kind === "cell" && e.row === r && e.rowspan === 1))
    for (const e of cells(model))
        if (covers(e, r, e.col))
            e.rowspan -= 1
    model.entries = model.entries.filter(e => e.kind !== "cell" || e.rowspan > 0)
    return model
}

function insertColumn(model, cell, after) {
    const col = after ? cell.col + cell.colspan - 1 : cell.col
    model.widths.splice(after ? col + 1 : col, 0, "auto")
    for (let r = model.rows - 1; r >= 0; --r) {
        const covering = cells(model).find(e => covers(e, r, col))
        if (covering && covering.col + covering.colspan - 1 > col && after) {
            if (covering.row === r)
                covering.colspan += 1
        } else if (!covering || covering.row === r || covering.rowspan === 1)
            insertAt(model, r, after ? col : col - 1, emptyCell(covering ? covering.header : false))
    }
    return model
}

function deleteColumn(model, cell) {
    if (model.widths.length <= 1)
        return null
    const col = cell.col
    model.widths.splice(col, 1)
    model.entries = model.entries.filter(e => !(e.kind === "cell" && e.col === col && e.colspan === 1))
    for (const e of cells(model))
        if (e.col <= col && col < e.col + e.colspan)
            e.colspan -= 1
    return model
}

// Two cells' text in one: [a] and [b] make [a b].
function joined(a, b) {
    const inner = t => t.startsWith("[") && t.endsWith("]") ? t.slice(1, -1).trim() : null
    if (inner(a) === null || inner(b) === null)
        return a
    return "[" + [inner(a), inner(b)].filter(t => t !== "").join(" ") + "]"
}

function merge(model, cell, direction) {
    const other = cells(model).find(e => direction === "right"
        ? e.row === cell.row && e.col === cell.col + cell.colspan && e.rowspan === cell.rowspan
        : e.col === cell.col && e.row === cell.row + cell.rowspan && e.colspan === cell.colspan)
    if (!other)
        return null
    if (direction === "right")
        cell.colspan += other.colspan
    else
        cell.rowspan += other.rowspan
    cell.body = joined(cell.body, other.body)
    model.entries.splice(model.entries.indexOf(other), 1)
    return model
}

function split(model, cell) {
    if (cell.colspan === 1 && cell.rowspan === 1)
        return null
    for (let r = cell.row + cell.rowspan - 1; r >= cell.row; --r)
        for (let k = r === cell.row ? 1 : 0; k < cell.colspan; ++k)
            insertAt(model, r, r === cell.row ? cell.col : cell.col - 1, emptyCell(cell.header))
    cell.colspan = 1
    cell.rowspan = 1
    return model
}

// The first row becomes the header (repeated on each page), or the header plain cells again.
function toggleHeader(model) {
    const had = cells(model).some(e => e.header)
    for (const e of cells(model))
        e.header = had ? false : e.row === 0
    return model
}

function setWidths(model, widths) {
    model.widths = widths.map(w => w.trim() || "auto")
    return model
}

function cellText(e) {
    if (e.kind !== "cell")
        return e.text
    const named = []
    if (e.colspan > 1) named.push(["colspan", String(e.colspan)])
    if (e.rowspan > 1) named.push(["rowspan", String(e.rowspan)])
    const all = named.concat(e.named).map(n => n[0] + ": " + n[1])
    if (all.length === 0)
        return e.body
    return e.body.startsWith("[") ? "table.cell(" + all.join(", ") + ")" + e.body
                                  : "table.cell(" + all.concat([e.body]).join(", ") + ")"
}

// The table call written out: {text (from the function's name to the closing parenthesis),
// focus (where the cursor goes in it: inside the focused cell)}. indent: its line's.
function write(model, focused, indent) {
    place(model)
    const pad = indent + "  "
    const lines = []
    let focus = -1
    const allAuto = model.widths.every(w => w === "auto")
    lines.push(pad + "columns: " + (allAuto ? String(model.widths.length) : "(" + model.widths.join(", ") + ")") + ",")
    for (const n of model.named)
        lines.push(pad + n[0] + ": " + n[1] + ",")
    let text = "table(\n" + lines.join("\n") + "\n"
    const groups = groupsOf(model)
    for (const g of groups) {
        text += pad + (g.header ? "table.header(" + model.headerNamed.map(n => n[0] + ": " + n[1] + ", ").join("") : "")
        g.entries.forEach((e, i) => {
            text += i > 0 ? ", " : ""
            if (e === focused)
                focus = text.length + cellText(e).length - e.body.length + (e.body.startsWith("[") ? 1 : 0)
            text += cellText(e)
        })
        text += (g.header ? ")," : ",") + "\n"
    }
    text += indent + ")"
    return { text, focus: focus < 0 ? text.length : focus }
}

// The entries one line each: the header's together, then each row's.
function groupsOf(model) {
    const groups = []
    for (const e of model.entries) {
        const key = e.header ? "header" : e.kind === "cell" ? "row" + e.row : "other" + groups.length
        const last = groups[groups.length - 1]
        if (last && last.key === key)
            last.entries.push(e)
        else
            groups.push({ key, header: e.header === true, entries: [e] })
    }
    return groups
}
