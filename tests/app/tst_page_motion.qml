import QtQuick
import QtTest
import PeerType

// PG-02…PG-07, PG-14, CU-02, CU-09, ML-01, ML-05: moving the cursor with the keys while the
// pages are the active side, from every kind of place.
AppCase {
    name: "PageMotion"

    readonly property string doc: "#set heading(numbering: \"1.\")\n= Title\n\n"
        + "First paragraph with *bold* and _emph_ and `raw` text.\nSecond line of it.\n\n"
        + "Link #link(\"https://x.org\")[here] and @goal ref.\n\n"
        + "Math $a + b$ inline.\n\n"
        + "$ sum_(i=1)^n x_i / 2 $\n\n"
        + "- item one\n- item two\n\n"
        + "#let name = \"code\"\n"
        + "== Goal <goal>\n\nLast line.\n"

    function initTestCase() { openProject({ "main.typ": doc }) }
    function init() {
        failOnWarning(/TypeError|ReferenceError/)
        setText(doc, 0)
        toPage()
    }
    // The lens over an equation takes the arrows while open: it is part of the motion.
    function lensOpen() { return preview.mathLens.isOpen }

    // Right from the start reaches the end, each press moving on (the lens counts its own steps),
    // and Left comes back; the cursor never sticks.
    function test_right_through_everything() {
        place(0)
        let stuck = 0
        for (let i = 0; i < 400 && cursor() < editor.length - 1; ++i) {
            const before = cursor()
            press(Qt.Key_Right)
            verify(cursor() >= before, "Right never goes back (at " + before + ")")
            stuck = cursor() === before ? stuck + 1 : 0
            verify(stuck < 2, "Right moves on from " + before + " "
                   + JSON.stringify(text().slice(before - 5, before + 5)))
        }
        verify(cursor() >= after("Last line") - 1, "Right reaches the end, at " + cursor())
    }
    function test_left_through_everything() {
        place(editor.length - 1)
        let stuck = 0
        // Before the title there is only code: Left may stop at the title or in that code.
        for (let i = 0; i < 400 && cursor() > at("Title"); ++i) {
            const before = cursor()
            press(Qt.Key_Left)
            verify(cursor() <= before, "Left never goes forward (at " + before + ")")
            stuck = cursor() === before ? stuck + 1 : 0
            verify(stuck < 2, "Left moves on from " + before + " "
                   + JSON.stringify(text().slice(before - 5, before + 5)))
        }
        verify(cursor() <= at("Title"), "Left reaches the start, at " + cursor())
    }

    // Each step on plain text shows: the page caret moves with it.
    function test_right_moves_the_page_caret() {
        place(at("First"))
        for (let i = 0; i < 10; ++i) {
            const c = myCaret()
            press(Qt.Key_Right)
            const k = myCaret()
            verify(k.page !== c.page || Math.abs(k.x - c.x) > 0.5 || Math.abs(k.top - c.top) > 0.5,
                   "the caret moved at step " + i)
        }
    }

    function test_right_passes_over_link_code() {
        place(after("Link "))
        press(Qt.Key_Right)
        compare(text().slice(cursor() - 1, cursor() + 1), "he",
                "one step lands after the first letter of the link's text")
        place(after("[here"))
        press(Qt.Key_Right)
        verify(cursor() >= after("here]"), "past the link's closing code, at " + cursor())
    }

    // ML-01, ML-05: into an equation the lens opens; out of its end it closes.
    function test_lens_opens_and_closes_with_arrows() {
        place(after("Math "))
        verify(!lensOpen())
        press(Qt.Key_Right)
        tryVerify(lensOpen, 2000, "the lens opens entering $a + b$")
        for (let i = 0; i < 20 && lensOpen(); ++i)
            press(Qt.Key_Right)
        verify(!lensOpen(), "Right leaves the equation")
        verify(cursor() >= after("$a + b$"), "after the equation, at " + cursor())
    }

    // PG-03: Down from the first line goes down line after line (an equation one line) to the
    // last; Up comes back.
    function test_down_and_up_visit_every_line() {
        place(at("Title"))
        const tops = [myCaret().top]
        for (let i = 0; i < 30 && cursor() < at("Last line"); ++i) {
            const c = myCaret()
            press(Qt.Key_Down)
            if (lensOpen()) {
                press(Qt.Key_Down) // out of the display equation's lens, below it
                continue
            }
            const k = myCaret()
            verify(k.page > c.page || k.top > c.top + 1, "Down goes lower at step " + i
                   + " from " + JSON.stringify(c) + " to " + JSON.stringify(k))
            tops.push(k.top)
        }
        verify(cursor() >= at("Last line"), "Down reaches the last line, at " + cursor())
        for (let i = 0; i < 30 && cursor() > after("Title"); ++i) {
            const c = myCaret()
            press(Qt.Key_Up)
            if (lensOpen()) {
                press(Qt.Key_Up)
                continue
            }
            verify(myCaret().top < c.top - 1 || myCaret().page < c.page, "Up goes higher at step " + i)
        }
        verify(cursor() <= after("Title"), "Up reaches the first line, at " + cursor())
    }
    function test_up_on_first_line_and_down_on_last_stay() {
        place(at("Title", 2))
        press(Qt.Key_Up)
        cursorIs(at("Title", 2), "Up on the first line")
        place(at("Last line", 3))
        press(Qt.Key_Down)
        cursorIs(at("Last line", 3), "Down on the last line")
    }
    // The column is kept across a short line.
    function test_down_keeps_the_column() {
        place(at("paragraph", 4))
        const x = myCaret().x
        press(Qt.Key_Down)
        press(Qt.Key_Down)
        press(Qt.Key_Up)
        press(Qt.Key_Up)
        verify(Math.abs(myCaret().x - x) < 4, "back in the same column: " + myCaret().x + " vs " + x)
    }

    // PG-04
    function test_home_and_end_data() {
        return [
            // A newline in markup is a space: the two source lines are one line on the page.
            { tag: "first paragraph", needle: "bold", line: "First paragraph", end: "of it." },
            { tag: "second source line", needle: "line of", line: "First paragraph", end: "of it." },
            { tag: "heading", needle: "itle", line: "Title", end: "Title" },
            { tag: "link line", needle: "ref", line: "Link", end: "ref." },
            { tag: "list item", needle: "two", line: "item two", end: "item two" },
        ]
    }
    function test_home_and_end(data) {
        place(at(data.needle, 1))
        press(Qt.Key_End)
        const endX = myCaret().x
        verify(cursor() >= after(data.end) - 1, "End: at " + cursor())
        press(Qt.Key_Home)
        verify(myCaret().x < endX, "Home goes left of End")
        verify(cursor() <= at(data.line) + 1, "Home: at " + cursor())
    }

    // PG-05
    function test_ctrl_down_by_paragraphs() {
        place(at("First"))
        press(Qt.Key_Down, Qt.ControlModifier)
        cursorIs(at("Link"), "Ctrl+Down: the next paragraph")
        press(Qt.Key_Up, Qt.ControlModifier)
        cursorIs(at("First"), "Ctrl+Up: back")
    }

    // PG-07, PG-14
    function test_shift_selects_and_escape_clears() {
        place(at("First"))
        press(Qt.Key_Right, Qt.ShiftModifier, 5)
        verify(editor.hasSelection)
        compare(editor.selectionStart, at("First"))
        compare(editor.selectedText, "First")
        verify(Workspace.carets.selections.some(s => s.mine), "the selection shows on the pages")
        press(Qt.Key_Down, Qt.ShiftModifier)
        verify(editor.selectionEnd > after("First"))
        press(Qt.Key_Escape)
        verify(!editor.hasSelection, "Esc clears it")
    }
    function test_shift_home_end() {
        place(at("bold"))
        press(Qt.Key_End, Qt.ShiftModifier)
        verify(editor.selectedText.endsWith("of it."), editor.selectedText)
        press(Qt.Key_Home, Qt.ShiftModifier)
        verify(editor.selectedText.startsWith("First"), editor.selectedText)
    }
    // A selection collapses to its side with a plain arrow.
    function test_arrow_collapses_selection() {
        editor.select(at("First"), after("First"))
        settle(100)
        press(Qt.Key_Left)
        cursorIs(at("First"), "Left collapses to the start")
        editor.select(at("First"), after("First"))
        settle(100)
        press(Qt.Key_Right)
        cursorIs(after("First"), "Right collapses to the end")
    }

    // CU-02: the faded page caret follows the source side's cursor.
    function test_caret_follows_source_cursor_data() {
        return [
            { tag: "heading", needle: "Title" },
            { tag: "strong", needle: "bold" },
            { tag: "raw", needle: "raw" },
            { tag: "link text", needle: "here" },
            { tag: "reference", needle: "goal ref", inexact: true }, // shows as "Section 2"
            { tag: "list", needle: "one" },
            { tag: "last", needle: "Last" },
        ]
    }
    function test_caret_follows_source_cursor(data) {
        toSource()
        place(at(data.needle, 1))
        const c = myCaret()
        verify(c !== null, "my caret shows")
        verify(c.exact || data.inexact === true, "exactly placed in " + data.tag)
        const k = caretOf(cursor())
        compare(c.page, k.page)
        compare(c.x, k.x)
    }
    // CU-03: code that draws nothing gets a faded caret nearby.
    function test_caret_in_code() {
        toSource()
        place(at("name =", 2))
        const c = myCaret()
        verify(c !== null, "a caret shows for code")
        verify(!c.exact, "not exact in code")
    }
}
