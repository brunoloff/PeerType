import QtQuick
import QtTest
import PeerType

// ML-01…ML-08, CU-11, CU-12: the math lens over equations on the pages.
AppCase {
    name: "MathLens"

    readonly property string doc: "= Math\n\nInline $a + b$ here and on.\n\nNext line of text.\n\n"
        + "$ sum_(i=1)^n x_i / (y + 2) $ <eq>\n\nAfter display.\n"
    readonly property var lens: preview ? preview.mathLens : null
    readonly property var view: lens ? lens.lensItem : null

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        setText(doc, 0)
        place(at("Next"))
        toPage()
    }
    function openInline(offset) {
        place(at("$a + b$", offset === undefined ? 2 : offset))
        tryVerify(() => lens.isOpen, 2000, "the lens opens")
        tryVerify(() => view.hasFocus, 2000, "the lens has the keyboard")
    }

    // ML-01
    function test_opens_with_the_equation_data() {
        return [
            { tag: "inline after $", needle: "$a + b$", offset: 1, eq: "$a + b$" },
            { tag: "inline middle", needle: "$a + b$", offset: 3, eq: "$a + b$" },
            { tag: "inline before closing $", needle: "$a + b$", offset: 6, eq: "$a + b$" },
            { tag: "display", needle: "sum_", offset: 2, eq: "$ sum_(i=1)^n x_i / (y + 2) $" },
        ]
    }
    function test_opens_with_the_equation(data) {
        place(at(data.needle, data.offset))
        tryVerify(() => lens.isOpen, 2000, "the lens opens")
        compare(view.text, data.eq)
        compare(view.cursorPosition, cursor() - at(data.eq), "the lens's cursor is the editor's")
    }
    function test_closed_outside_equations_data() {
        return [
            { tag: "before inline", needle: "$a + b$", offset: 0 },
            { tag: "after inline", needle: "$a + b$", offset: 7 },
            { tag: "text", needle: "Next", offset: 2 },
            { tag: "after display", needle: "After", offset: 0 },
        ]
    }
    function test_closed_outside_equations(data) {
        place(at(data.needle, data.offset))
        settle(100)
        verify(!lens.isOpen, "no lens")
    }
    function test_source_side_has_no_lens() {
        toSource()
        place(at("$a + b$", 2))
        verify(!lens.isOpen)
    }

    // ML-02, ML-03
    function test_display_math_opens_a_gap() {
        place(at("sum_", 1))
        tryVerify(() => lens.isOpen, 2000)
        verify(lens.block)
        tryVerify(() => lens.gapPage >= 0 && lens.gap > 0, 2000, "a gap for the lens")
    }
    function test_inline_math_floats() {
        openInline()
        verify(!lens.block)
        compare(lens.gapPage, -1, "no gap for inline math")
    }

    // ML-04
    function test_typing_in_the_lens() {
        openInline(6)
        type("+c")
        verify(text().indexOf("$a + b+c$") >= 0, JSON.stringify(text()))
        compare(view.text, "$a + b+c$")
        cursorIs(at("$a + b+c$", 8), "the editor's cursor follows the lens")
        verify(lens.isOpen, "still open")
    }

    // ML-05: leaving by each edge.
    function test_right_past_the_end() {
        openInline(6)
        press(Qt.Key_Right)
        press(Qt.Key_Right)
        verify(!lens.isOpen, "closed")
        verify(cursor() >= after("$a + b$"), "after the equation: " + cursor())
    }
    function test_left_past_the_start() {
        openInline(1)
        press(Qt.Key_Left)
        press(Qt.Key_Left)
        verify(!lens.isOpen, "closed")
        verify(cursor() <= at("$a + b$"), "before the equation: " + cursor())
    }
    function test_escape_goes_after_the_equation() {
        openInline(3)
        press(Qt.Key_Escape)
        verify(!lens.isOpen)
        cursorIs(after("$a + b$"), "Esc")
        compare(win.cursorSide, "page")
    }
    function test_ctrl_enter_goes_to_the_source() {
        openInline(3)
        press(Qt.Key_Return, Qt.ControlModifier)
        verify(!lens.isOpen)
        compare(win.cursorSide, "source")
        cursorIs(at("$a + b$", 3), "the cursor stays in the equation")
    }
    function test_down_and_up_leave_by_lines() {
        openInline(3)
        press(Qt.Key_Down)
        verify(!lens.isOpen, "Down leaves")
        verify(cursor() >= at("Next") && cursor() <= after("Next line of text."), "on the line below: " + cursor())
        openInline(3)
        press(Qt.Key_Up)
        verify(!lens.isOpen, "Up leaves")
        verify(cursor() <= after("= Math"), "on the line above: " + cursor())
    }
    function test_down_out_of_display_math() {
        place(at("sum_", 1))
        tryVerify(() => lens.isOpen, 2000)
        tryVerify(() => view.hasFocus, 2000)
        press(Qt.Key_Down)
        verify(!lens.isOpen)
        verify(cursor() >= at("After"), "below the display equation: " + cursor())
    }

    // ML-06
    function test_shift_carries_the_selection_out() {
        openInline(5)
        press(Qt.Key_Right, Qt.ShiftModifier)
        press(Qt.Key_Right, Qt.ShiftModifier)
        press(Qt.Key_Right, Qt.ShiftModifier)
        verify(editor.hasSelection, "a selection in the editor")
        compare(editor.selectionStart, at("$a + b$", 5))
        verify(editor.selectionEnd >= after("$a + b$"), "out of the equation: " + editor.selectionEnd)
    }

    // ML-07, CU-12
    function test_errors_show_in_the_footer() {
        openInline(6)
        type("/")
        tryVerify(() => view.error !== "", 3000, "the error shows: " + JSON.stringify(Workspace.diagnostics))
        verify(lens.fadedAreas.length > 0, "the equation fades on the page")
        verify(lens.stale, "the pages are stale")
        type("2")
        tryVerify(() => view.error === "", 3000, "the error goes")
        compare(lens.fadedAreas.length, 0)
    }

    // ML-08
    function test_remote_edit_shows_in_the_lens() {
        openInline(3)
        const at1 = at("b$")
        editor.replaceRange(at1, at1 + 1, "beta")
        settle()
        tryCompare(view, "text", "$a + beta$")
        verify(lens.isOpen)
    }

    // The display equation's label in the lens (WG-06 for equations).
    function test_display_lens_knows_the_label() {
        place(at("sum_", 1))
        tryVerify(() => lens.isOpen, 2000)
        verify(lens.labelled !== null, "the equation's label is found")
        compare(lens.labelled.label.name, "eq")
    }

    // CU-11: carets inside the equation at glyph edges, moving with the cursor.
    function test_carets_inside_math() {
        toSource()
        const start = at("sum_")
        let last = null
        for (let p = start; p < at(" $ <eq>"); ++p) {
            place(p)
            const c = myCaret()
            verify(c !== null, "a caret at " + p)
            if (last)
                verify(c.page === last.page, "same page")
            last = c
        }
        const big = caretOf(at("sum") + 1)
        const small = caretOf(at("x_i") + 1)
        verify(big.height >= small.height, "a big operator's caret is at least as tall")
    }
}
