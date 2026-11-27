import QtQuick
import QtTest
import "../../src/ui/qml/Cards.js" as Cards

// The cards' reasoning: which card a place calls for, controls for parameters, values and the
// edits that set arguments.
TestCase {
    name: "Cards"

    function range(start, end) { return { start, end } }
    // #block(width: 50%)[x] at 0: the call as TypstEditor.inspect gives it.
    readonly property string blockText: "#block(width: 50%)[x]"
    function blockCall() {
        return { name: "block", range: range(0, 21), callee: range(1, 6), parens: range(6, 18),
                 args: range(6, 21), set: false,
                 items: [{ name: "width", range: range(7, 17), value: range(14, 17), kind: "numeric", call: null },
                         { name: null, range: range(18, 21), value: range(18, 21), kind: "content block", call: null }] }
    }
    function textOf(from, to) { return blockText.slice(from, to) }
    function apply(text, edit) { return text.slice(0, edit.from) + edit.text + text.slice(edit.to) }
    function info(names, extra) {
        const i = { calls: names.map(n => ({ name: n, items: [] })), reference: null, generated: null, labelled: null }
        return Object.assign(i, extra || {})
    }

    function test_chooseCard() {
        compare(Cards.chooseCard(info(["block"]), [], []), "inspector")
        compare(Cards.chooseCard(info(["image", "figure"]), [], []), "figure")
        compare(Cards.chooseCard(info(["text", "figure"]), [], []), "inspector")
        compare(Cards.chooseCard(info(["table.cell", "table", "figure"]), [], []), "table")
        compare(Cards.chooseCard(info(["footnote"]), [], []), "footnote")
        compare(Cards.chooseCard(info(["outline"]), [], []), "generated")
        compare(Cards.chooseCard(info(["link"]), [], []), "")
        compare(Cards.chooseCard(info([], { generated: { kind: "let" } }), [], []), "generated")
        compare(Cards.chooseCard(info([], { labelled: { kind: "heading" } }), [], []), "label")
        compare(Cards.chooseCard(info([], { labelled: { kind: "equation" } }), [], []), "")
        const at = { reference: { form: "at", name: "knuth" } }
        compare(Cards.chooseCard(info([], at), [], ["knuth"]), "cite")
        compare(Cards.chooseCard(info([], at), ["knuth"], ["knuth"]), "ref")
        compare(Cards.chooseCard(info([], at), [], []), "ref")
        compare(Cards.chooseCard(info(["cite"], { reference: { form: "cite", name: "k" } }), [], []), "cite")
        compare(Cards.chooseCard({}, [], []), "")
    }

    function test_controls() {
        const p = (types, options) => ({ types, options: options || [] })
        compare(Cards.controlFor(p(["relative", "auto"])), "length")
        compare(Cards.controlFor(p(["color", "gradient", "none"])), "color")
        compare(Cards.controlFor(p(["bool"])), "bool")
        compare(Cards.controlFor(p([], ["\"cover\"", "\"contain\""])), "enum")
        compare(Cards.controlFor(p(["alignment", "auto", "none"])), "alignment")
        compare(Cards.controlFor(p(["content", "none"])), "content")
        compare(Cards.controlFor(p(["str"])), "string")
        compare(Cards.controlFor(p(["dictionary"])), "code")
        compare(Cards.controlFor(null), "code")
        compare(Cards.choicesFor(p(["alignment", "auto", "none"]))[0], "auto")
        compare(Cards.unitsFor(p(["relative", "fraction"])), ["pt", "mm", "cm", "in", "em", "%", "fr"])
        compare(Cards.unitsFor(p(["ratio"])), ["%"])
    }

    function test_values() {
        compare(Cards.parseLength("1.5em"), { number: 1.5, unit: "em" })
        compare(Cards.parseLength("50%"), { number: 50, unit: "%" })
        compare(Cards.parseLength("auto"), null)
        compare(Cards.parseLength("50% + 1em"), null)
        compare(Cards.formatLength(2.50001, "cm"), "2.5cm")
        compare(Cards.parseColor("red"), "#ff4136")
        compare(Cards.parseColor("rgb(\"#AABBCC\")"), "#aabbcc")
        compare(Cards.parseColor("rgb(255, 0, 16)"), "#ff0010")
        compare(Cards.parseColor("luma(100%)"), "#ffffff")
        compare(Cards.parseColor("gradient.linear(red, blue)"), "")
        compare(Cards.formatColor("#FF4136"), "red")
        compare(Cards.formatColor("#123456"), "rgb(\"#123456\")")
        compare(Cards.unquote("\"a\\\"b\""), "a\"b")
        compare(Cards.quote("a\"b"), "\"a\\\"b\"")
        compare(Cards.uncontent("[Hi *there*]"), "Hi *there*")
        compare(Cards.content("x"), "[x]")
    }

    function test_setArgs() {
        const call = blockCall()
        compare(apply(blockText, Cards.setArg(call, "width", "80%", textOf)), "#block(width: 80%)[x]")
        compare(apply(blockText, Cards.setArg(call, "fill", "red", textOf)), "#block(width: 50%, fill: red)[x]")
        compare(apply(blockText, Cards.setArg(call, "width", "", textOf)), "#block[x]")
        compare(Cards.setArg(call, "fill", "", textOf), null)
        const bare = { name: "figure", range: range(0, 10), callee: range(1, 7), parens: null, args: range(7, 10), items: [] }
        compare(apply("#figure[x]", Cards.setArg(bare, "gap", "1em", textOf)), "#figure(gap: 1em)[x]")
        compare(Cards.summary(call, textOf), "width: 50%")
    }

    function test_removeArgsAmongOthers() {
        const text = "#rect(width: 1cm, fill: red, inset: 2pt)"
        const call = { name: "rect", range: range(0, 40), callee: range(1, 5), parens: range(5, 40), args: range(5, 40),
                       items: [{ name: "width", range: range(6, 16), value: range(13, 16) },
                               { name: "fill", range: range(18, 27), value: range(24, 27) },
                               { name: "inset", range: range(29, 39), value: range(36, 39) }] }
        const t = (a, b) => text.slice(a, b)
        compare(apply(text, Cards.setArg(call, "fill", "", t)), "#rect(width: 1cm, inset: 2pt)")
        compare(apply(text, Cards.setArg(call, "inset", "", t)), "#rect(width: 1cm, fill: red)")
        compare(apply(text, Cards.setArg(call, "width", "", t)), "#rect(fill: red, inset: 2pt)")
    }

    function test_generatedText() {
        verify(Cards.generatedText({ generated: { kind: "let", name: "who" } }, "").includes("#let who"))
        verify(Cards.generatedText({ generated: { kind: "show", name: "heading" } }, "").includes("for heading"))
        verify(Cards.generatedText({}, "outline").includes("headings"))
    }

    function test_rowsAndAddable() {
        const call = blockCall()
        call.params = [{ name: "width", named: true, positional: false, settable: true, types: ["relative"], options: [] },
                       { name: "fill", named: true, positional: false, settable: true, types: ["color"], options: [] },
                       { name: "body", named: false, positional: true, settable: true, types: ["content", "none"], options: [] }]
        const rows = Cards.rowsOf(call)
        compare(rows.length, 1)
        compare(rows[0].name, "width")
        compare(Cards.addable(call).map(p => p.name), ["fill"])
        const v = { name: "v", set: false, params: [{ name: "amount", positional: true, named: false, types: ["relative", "fraction"], options: [] }],
                    items: [{ name: null, kind: "numeric", value: range(3, 6), range: range(3, 6) }] }
        compare(Cards.rowsOf(v)[0].name, "amount")
        compare(Cards.addable({ items: [], set: true, params: [{ name: "x", named: true, settable: false }] }), [])
    }

    function test_startValue() {
        compare(Cards.startValue({ default: "1.2em", types: ["length"], options: [] }), "1.2em")
        compare(Cards.startValue({ default: "(:)", types: ["relative", "dictionary"], options: [] }), "1em")
        compare(Cards.startValue({ default: null, types: ["bool"], options: [] }), "true")
        compare(Cards.startValue({ default: null, types: ["dictionary", "auto"], options: [] }), "auto")
    }
}
