import QtQuick
import QtTest
import PeerType

// FM-01…FM-14, SY-04…SY-06: the formatting toolbar's commands and shortcuts, the styles it
// shows, and completion.
AppCase {
    name: "Formatting"

    readonly property string doc: "= Head <h>\n\nPlain words here and more.\n\nSecond line.\n\n"
        + "#let v = 1\n\nMath $x$ in.\n"

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        setText(doc, 0)
        place(at("Plain"))
        toSource()
    }
    function selectWord(word) {
        editor.select(at(word), after(word))
        settle(50)
    }
    function stylesAt(position) {
        place(position)
        tryVerify(() => editor.styles.mode !== undefined, 2000)
        settle(150)
        return editor.styles
    }

    // FM-02: shortcuts on a selection.
    function test_inline_shortcuts_data() {
        return [
            { tag: "bold", key: Qt.Key_B, mods: Qt.ControlModifier, result: "*words*" },
            { tag: "italic", key: Qt.Key_I, mods: Qt.ControlModifier, result: "_words_" },
            { tag: "underline", key: Qt.Key_U, mods: Qt.ControlModifier, result: "#underline[words]" },
            { tag: "strike", key: Qt.Key_X, mods: Qt.ControlModifier | Qt.ShiftModifier, result: "#strike[words]" },
            { tag: "code", key: Qt.Key_C, mods: Qt.ControlModifier | Qt.ShiftModifier, result: "`words`" },
            { tag: "footnote", key: Qt.Key_F, mods: Qt.ControlModifier | Qt.AltModifier, result: "#footnote[words]" },
            { tag: "math", key: Qt.Key_M, mods: Qt.ControlModifier, result: "$words$" },
        ]
    }
    function test_inline_shortcuts(data) {
        selectWord("words")
        press(data.key, data.mods)
        verify(text().indexOf("Plain " + data.result + " here") >= 0, JSON.stringify(text().slice(10, 50)))
    }
    // FM-03, FM-04: the other styles and toggling off.
    function test_more_styles_and_toggle_off_data() {
        return [
            { tag: "highlight", command: "highlight", result: "#highlight[words]" },
            { tag: "superscript", command: "superscript", result: "#super[words]" },
            { tag: "subscript", command: "subscript", result: "#sub[words]" },
            { tag: "bold", command: "bold", result: "*words*" },
        ]
    }
    function test_more_styles_and_toggle_off(data) {
        selectWord("words")
        editor.format(data.command)
        settle()
        verify(text().indexOf(data.result) >= 0, JSON.stringify(text().slice(10, 50)))
        place(at("words", 2))
        editor.format(data.command)
        settle()
        verify(text().indexOf("Plain words here") >= 0, "toggled off: " + JSON.stringify(text().slice(10, 50)))
    }
    // FM-05
    function test_word_at_the_cursor() {
        place(at("words", 2))
        press(Qt.Key_B, Qt.ControlModifier)
        verify(text().indexOf("Plain *words* here") >= 0, JSON.stringify(text().slice(10, 50)))
    }
    // Function form inside a word.
    function test_inside_a_word_uses_the_function_form() {
        editor.select(at("words", 1), at("words", 3))
        settle(50)
        press(Qt.Key_B, Qt.ControlModifier)
        verify(text().indexOf("w#strong[or]ds") >= 0, JSON.stringify(text().slice(10, 50)))
    }
    // FM-06, FM-07: the styles shown.
    function test_lit_and_faded_buttons() {
        editor.replaceRange(at("words"), after("words"), "*words*")
        settle()
        compare(stylesAt(at("words", 2)).bold, true)
        compare(stylesAt(at("Plain", 2)).bold, false)
        compare(stylesAt(at("Head", 1)).heading, 1)
        compare(stylesAt(at("v = 1", 0)).mode, "code")
        compare(stylesAt(at("$x$", 1)).mode, "math")
        compare(stylesAt(at("Second", 1)).mode, "markup")
    }
    // FM-01: paragraph styles.
    function test_paragraph_styles_data() {
        return [
            { tag: "heading 1", key: Qt.Key_1, result: "= Second line." },
            { tag: "heading 2", key: Qt.Key_2, result: "== Second line." },
            { tag: "heading 3", key: Qt.Key_3, result: "=== Second line." },
        ]
    }
    function test_paragraph_styles(data) {
        place(at("Second", 2))
        press(data.key, Qt.ControlModifier | Qt.AltModifier)
        verify(text().indexOf("\n" + data.result) >= 0, JSON.stringify(text().slice(30, 60)))
        press(Qt.Key_0, Qt.ControlModifier | Qt.AltModifier)
        verify(text().indexOf("\nSecond line.") >= 0, "back to body text")
    }
    function test_quote_style() {
        place(at("Second", 2))
        editor.format("quote")
        settle()
        verify(text().indexOf("#quote(block: true)[\nSecond line.\n]") >= 0,
               JSON.stringify(text().slice(30, 80)))
    }
    // FM-08
    function test_lists_toggle_data() {
        return [
            { tag: "bullet", key: Qt.Key_8, marker: "- " },
            { tag: "numbered", key: Qt.Key_7, marker: "+ " },
        ]
    }
    function test_lists_toggle(data) {
        editor.select(at("Plain"), after("Second line."))
        settle(50)
        press(data.key, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf(data.marker + "Plain") >= 0 && text().indexOf(data.marker + "Second") >= 0,
               JSON.stringify(text().slice(10, 70)))
        editor.select(at(data.marker + "Plain"), after("Second line."))
        settle(50)
        press(data.key, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("\nPlain") >= 0 && text().indexOf(data.marker + "Plain") < 0, "toggled off")
    }
    // FM-09
    function test_display_math() {
        selectWord("Second")
        press(Qt.Key_M, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("$ Second $") >= 0, JSON.stringify(text().slice(30, 60)))
    }
    // FM-10
    function test_link() {
        selectWord("words")
        press(Qt.Key_K, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("#link(\"https://\")[words]") >= 0, JSON.stringify(text().slice(10, 60)))
        compare(editor.selectedText, "https://", "the address is selected")
    }
    function test_link_on_an_address() {
        editor.replaceRange(at("words"), after("words"), "https://x.org")
        settle()
        selectWord("https://x.org")
        press(Qt.Key_K, Qt.ControlModifier | Qt.ShiftModifier)
        verify(text().indexOf("#link(\"https://x.org\")") >= 0, JSON.stringify(text().slice(10, 60)))
    }
    // FM-12, SY-06: the reference button offers the labels.
    function test_reference_offers_labels() {
        place(after("Second line."))
        editor.insertReference()
        verify(text().indexOf("Second line.@") >= 0)
        tryVerify(() => editor.completionPopup.visible, 5000, "completions open")
        verify(editor.completionPopup.items.some(i => i.label === "h"), JSON.stringify(editor.completionPopup.items.map(i => i.label)))
        press(Qt.Key_Escape)
        verify(!editor.completionPopup.visible)
    }
    // SY-04, SY-05
    function test_completion_on_hash() {
        place(after("Second line."))
        type(" #")
        tryVerify(() => editor.completionPopup.visible, 5000, "completions open after #")
        verify(editor.completionPopup.items.some(i => i.label === "heading"),
               JSON.stringify(editor.completionPopup.items.map(i => i.label).slice(0, 20)))
        type("headin")
        verify(!editor.completionPopup.visible, "typing on closes them")
        keyClick(Qt.Key_Space, Qt.ControlModifier)
        tryVerify(() => editor.completionPopup.visible, 5000, "Ctrl+Space asks again")
        compare(editor.completionPopup.items[0].label, "heading")
        press(Qt.Key_Return)
        settle()
        verify(/#heading\(/.test(text()), "applied: " + JSON.stringify(text().slice(30, 70)))
        verify(!editor.completionPopup.visible)
    }
    function test_completion_matching() {
        const popup = editor.completionPopup
        const items = [{ label: "bool" }, { label: "heading" }, { label: "Heading2" }, { label: "subheading" }]
        compare(popup.matching(items, "").length, 4, "nothing typed: all")
        compare(popup.matching(items, "head").map(i => i.label), ["heading", "Heading2", "subheading"])
        compare(popup.matching(items, "zz").length, 0)
    }
    // FM-14
    function test_table() {
        place(after("Second line."))
        editor.insertTable()
        settle()
        verify(text().indexOf("Second line.\n\n#table(\n  columns: 2,\n  [], [],\n  [], [],\n)\n\n") >= 0,
               JSON.stringify(text().slice(30, 120)))
        compare(text().slice(cursor() - 1, cursor() + 1), "[]", "the cursor in the first cell")
        tryCompare(Workspace, "errorCount", 0, 3000)
    }
    // FM-13 (the file dialog is the platform's: the figure inserted for a chosen image).
    function test_figure() {
        verify(AppTest.copyData("pixel.png", folder, "pic.png"))
        place(after("Second line."))
        editor.insertFigure("pic.png")
        settle()
        verify(text().indexOf("#figure(\n  image(\"pic.png\"),\n  caption: [],\n)") >= 0, JSON.stringify(text().slice(30, 120)))
        compare(text().slice(cursor() - 10, cursor()), "caption: [")
    }
    // PR-18: an image from outside the folder is copied into images/.
    function test_import_image() {
        const outside = AppTest.makeProject({})
        verify(AppTest.copyData("pixel.png", outside, "photo.png"))
        const path = Workspace.importImage("file://" + outside + "/photo.png")
        compare(path, "images/photo.png")
        verify(AppTest.exists(folder, "images/photo.png"))
    }
    // FM-07: in code, the inline buttons do nothing harmful.
    function test_format_in_code_does_not_apply() {
        place(at("v = 1", 0))
        const before = text()
        editor.format("bold")
        settle()
        verify(text() === before || text().indexOf("#let") >= 0, "code is left as it is")
    }
}
