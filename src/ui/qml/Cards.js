.pragma library

// The preview's cards' reasoning, apart from their looks: which card the cursor's place calls
// for, which control edits a parameter, values as Typst writes them, and the edits that set an
// argument. Calls and ranges are as TypstEditor.inspect gives them (UTF-16 positions).

// Typst's named colours, as rgb hex.
const namedColors = {
    black: "#000000", gray: "#aaaaaa", silver: "#dddddd", white: "#ffffff", navy: "#001f3f",
    blue: "#0074d9", aqua: "#7fdbff", teal: "#39cccc", eastern: "#239dad", purple: "#b10dc9",
    fuchsia: "#f012be", maroon: "#85144b", red: "#ff4136", orange: "#ff851b", yellow: "#ffdc00",
    olive: "#3d9970", green: "#2ecc40", lime: "#01ff70"
}
const lengthUnits = ["pt", "mm", "cm", "in", "em"]
const alignments = ["left", "center", "right", "start", "end", "top", "horizon", "bottom"]
// Calls whose text is made by Typst rather than written: the generated card explains them.
const generators = ["outline", "bibliography"]

// The argument of a call with a name, or null.
function argNamed(call, name) {
    return call.items.find(a => a.name === name) || null
}

// The card for an inspection ("ref", "cite", "footnote", "table", "figure", "generated",
// "inspector", "label") or "" for none. labels and keys: the project's label names and
// bibliography keys, telling a reference from a citation.
function chooseCard(info, labels, keys) {
    if (!info || info.calls === undefined)
        return ""
    const ref = info.reference
    if (ref)
        return ref.form === "cite" || (ref.form === "at" && keys.includes(ref.name) && !labels.includes(ref.name)) ? "cite" : "ref"
    const names = info.calls.map(c => c.name)
    const inner = names[0] || ""
    if (inner === "link")
        return ""
    if (inner === "footnote")
        return "footnote"
    if (generators.includes(inner))
        return "generated"
    if (names.includes("table"))
        return "table"
    if (names.includes("figure") && !names.slice(0, names.indexOf("figure")).some(n => n !== "image"))
        return "figure"
    if (inner !== "")
        return "inspector"
    if (info.generated)
        return "generated"
    if (info.labelled && info.labelled.kind === "heading")
        return "label"
    return ""
}

// The table call the cursor is in, or null.
function tableOf(info) {
    return info.calls.find(c => c.name === "table") || null
}

// What a parameter is edited with: "bool", "enum", "length", "color", "alignment", "string",
// "content", "int", "number" or "code" (the value as written).
function controlFor(param) {
    if (!param)
        return "code"
    const types = param.types.filter(t => t !== "auto" && t !== "none")
    if (param.options.length > 0 && types.every(t => t === "str" || t === "int" || t === "function"))
        return "enum"
    if (types.length === 1 && types[0] === "bool")
        return "bool"
    if (types.includes("color"))
        return "color"
    if (types.some(t => ["length", "relative", "fraction", "ratio"].includes(t)) && !types.includes("content"))
        return "length"
    if (types.length === 1 && types[0] === "alignment")
        return "alignment"
    if (types.includes("content"))
        return "content"
    if (types.length === 1 && types[0] === "str")
        return "string"
    if (types.length === 1 && types[0] === "int")
        return "int"
    if (types.length === 1 && types[0] === "float")
        return "number"
    return "code"
}

// The choices of an "enum" or "alignment" parameter, with auto and none where it takes them.
function choicesFor(param) {
    const special = ["auto", "none"].filter(t => param.types.includes(t))
    const own = controlFor(param) === "alignment" ? alignments : param.options
    return special.concat(own)
}

// The units a "length" parameter takes.
function unitsFor(param) {
    const types = param.types
    let units = types.includes("length") || types.includes("relative") ? lengthUnits.slice() : []
    if (types.includes("relative") || types.includes("ratio"))
        units.push("%")
    if (types.includes("fraction"))
        units.push("fr")
    return units
}

// "1.5em" as {number: 1.5, unit: "em"}; null for anything else ("auto", "50% + 1em").
function parseLength(text) {
    const m = /^\s*(-?\d*\.?\d+)\s*(pt|mm|cm|in|em|%|fr)\s*$/.exec(text)
    return m ? { number: Number(m[1]), unit: m[2] } : null
}

function formatLength(number, unit) {
    return String(Math.round(number * 1000) / 1000) + unit
}

// A colour as written ("red", rgb("#ff0000"), rgb(255, 0, 0), luma(50%)) as "#rrggbb", or "".
function parseColor(text) {
    const t = text.trim()
    if (namedColors[t])
        return namedColors[t]
    let m = /^rgb\(\s*"(#[0-9a-fA-F]{6})(?:[0-9a-fA-F]{2})?"\s*\)$/.exec(t)
    if (m)
        return m[1].toLowerCase()
    m = /^rgb\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)$/.exec(t)
    if (m)
        return "#" + [m[1], m[2], m[3]].map(n => Math.min(255, Number(n)).toString(16).padStart(2, "0")).join("")
    m = /^luma\(\s*(\d+(?:\.\d+)?)(%?)\s*\)$/.exec(t)
    if (m) {
        const v = Math.round(m[2] === "%" ? Number(m[1]) * 2.55 : Number(m[1]))
        return "#" + Math.min(255, v).toString(16).padStart(2, "0").repeat(3)
    }
    return ""
}

// A colour picked ("#rrggbb") as Typst writes it: by name if it has one.
function formatColor(hex) {
    const h = hex.toLowerCase()
    for (const name in namedColors)
        if (namedColors[name] === h)
            return name
    return "rgb(\"" + h + "\")"
}

// A string's value as written ("\"a\\\"b\"") and back.
function unquote(text) {
    const t = text.trim()
    if (t.length < 2 || !t.startsWith("\"") || !t.endsWith("\""))
        return t
    return t.slice(1, -1).replace(/\\(.)/g, "$1")
}
function quote(text) {
    return "\"" + text.replace(/\\/g, "\\\\").replace(/"/g, "\\\"") + "\""
}

// Content as written ("[Some *text*]") without its brackets, and back.
function uncontent(text) {
    const t = text.trim()
    return t.startsWith("[") && t.endsWith("]") ? t.slice(1, -1) : t
}
function content(text) {
    return "[" + text + "]"
}

// The edit that gives a call's argument a value: {from, to, text}. An empty value removes the
// argument. textOf(from, to) reads the source.
function setArg(call, name, value, textOf) {
    const arg = argNamed(call, name)
    if (arg && value !== "")
        return { from: arg.value.start, to: arg.value.end, text: value }
    if (arg)
        return removeArg(call, arg, textOf)
    if (value === "")
        return null
    return addArg(call, name + ": " + value)
}

// A positional argument's new value (it cannot be removed this way).
function setPositional(arg, value) {
    return value === "" ? null : { from: arg.value.start, to: arg.value.end, text: value }
}

function addArg(call, written) {
    if (!call.parens)
        return { from: call.args.start, to: call.args.start, text: "(" + written + ")" }
    const inside = call.items.filter(a => a.range.end <= call.parens.end)
    if (inside.length === 0)
        return { from: call.parens.start + 1, to: call.parens.start + 1, text: written }
    const last = inside[inside.length - 1]
    return { from: last.range.end, to: last.range.end, text: ", " + written }
}

// Removes an argument with the comma and spaces after it (or before it, for the last).
function removeArg(call, arg, textOf) {
    const inside = call.parens ? call.items.filter(a => a.range.end <= call.parens.end) : []
    const index = inside.indexOf(arg)
    if (index < 0)
        return { from: arg.range.start, to: arg.range.end, text: "" }
    if (index + 1 < inside.length)
        return { from: arg.range.start, to: inside[index + 1].range.start, text: "" }
    if (index > 0)
        return { from: inside[index - 1].range.end, to: arg.range.end, text: "" }
    // The only one: the parentheses go too when content follows them (#figure()[x] is #figure[x]).
    const rest = textOf(call.parens.end, call.args.end).trim()
    if (rest.startsWith("["))
        return { from: call.parens.start, to: call.parens.end, text: "" }
    return { from: call.parens.start + 1, to: call.parens.end - 1, text: "" }
}

// A short account of a call's named arguments: "width: 50% · fill: red".
function summary(call, textOf) {
    const named = call.items.filter(a => a.name !== null)
    const shown = named.slice(0, 3).map(a => a.name + ": " + clip(textOf(a.value.start, a.value.end), 18))
    return shown.join(" · ") + (named.length > 3 ? " …" : "")
}

function clip(text, length) {
    const t = text.replace(/\s+/g, " ")
    return t.length > length ? t.slice(0, length - 1) + "…" : t
}

// What the generated card says about where the text comes from.
function generatedText(info, callName) {
    if (callName === "outline")
        return "The outline is made from the document's headings: edit them, or the outline's options in the source."
    if (callName === "bibliography")
        return "The bibliography is made from the cited entries of the bibliography file."
    const g = info.generated
    const named = g.name ? " " + g.name : ""
    switch (g.kind) {
    case "let": return "This text comes from #let" + named + ": it shows wherever" + named + " is used."
    case "for": return "This text is repeated by a for loop."
    case "while": return "This text is repeated by a while loop."
    case "context": return "This text is worked out by a context expression."
    case "show": return "This text is made by a show rule" + (g.name ? " for " + g.name : "") + "."
    default: return "This text is made by a function."
    }
}

// The rows of a call's property sheet: its arguments with their parameters, in order, leaving
// out positional content (edited on the page itself): [{name, param, arg}].
function rowsOf(call) {
    const params = call.params || []
    const positional = params.filter(p => p.positional)
    const rows = []
    let index = 0
    for (const arg of call.items) {
        if (arg.name !== null) {
            rows.push({ name: arg.name, param: params.find(p => p.name === arg.name) || null, arg })
            continue
        }
        const param = positional[Math.min(index++, positional.length - 1)] || null
        if (param && controlFor(param) !== "content" && arg.kind !== "content block")
            rows.push({ name: param.name, param, arg })
    }
    return rows
}

// The parameters a call could be given by name and is not: for a set rule, those it can set.
function addable(call) {
    return (call.params || []).filter(p => p.named && (!call.set || p.settable) && p.name !== "body"
                                         && p.name !== "children" && !argNamed(call, p.name))
}

// A value to start a newly added argument with: its default when Typst writes one simply, else
// one of the kind it takes.
function startValue(param) {
    const d = param.default
    if (d !== null && d !== "" && !d.startsWith("(") && !d.includes("\n"))
        return d
    switch (controlFor(param)) {
    case "bool": return "true"
    case "length": return param.types.includes("length") || param.types.includes("relative") ? "1em" : "1fr"
    case "color": return "black"
    case "content": return "[]"
    case "string": return "\"\""
    case "enum": case "alignment": return choicesFor(param)[0] || "auto"
    default: return param.types.includes("auto") ? "auto" : "none"
    }
}
