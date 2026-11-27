import QtQuick

// Editing helpers on the editor's text: words and lines for double and triple clicks, paragraphs
// for Ctrl+Up and Ctrl+Down, and Enter as a word processor's while the pages are active.
QtObject {
    id: helper
    required property TextEdit area

    // Where a double click selects a word and a triple click a line, as the same clicks do here:
    // a word is a run of letters, digits and underscores (anything else is a word of one
    // character); a line runs between newlines.
    function unitBounds(position, unit) {
        const t = area.text
        if (unit === "line") {
            const end = t.indexOf("\n", position)
            return { from: t.lastIndexOf("\n", position - 1) + 1, to: end < 0 ? t.length : end }
        }
        // Letters (of any script with case), digits and underscores: Qt's JavaScript has no
        // Unicode classes in regular expressions.
        const word = c => c !== undefined && (c.toLowerCase() !== c.toUpperCase() || /[0-9_]/.test(c))
        let from = position
        let to = position
        if (word(t[position]) || word(t[position - 1])) {
            while (from > 0 && word(t[from - 1]))
                --from
            while (to < t.length && word(t[to]))
                ++to
        } else if (position < t.length) {
            to = position + 1
        }
        return { from: from, to: to }
    }
    // Ctrl+Down: the start of the next paragraph; Ctrl+Up: the start of this one, or of the
    // one before when already there. Paragraphs are separated by blank lines.
    function paragraphFrom(direction, select) {
        const t = area.text
        let p = area.cursorPosition
        if (direction > 0) {
            const blank = t.indexOf("\n\n", p)
            p = blank < 0 ? t.length : blank
            while (p < t.length && t[p] === "\n")
                ++p
        } else {
            let i = p - 1
            while (i > 0 && t[i] === "\n")
                --i
            const blank = t.lastIndexOf("\n\n", i)
            p = blank < 0 ? 0 : blank + 2
            while (p < t.length && t[p] === "\n")
                ++p
        }
        if (select)
            area.moveCursorSelection(p, TextEdit.SelectCharacters)
        else
            area.cursorPosition = p
    }
    // Backspace with the pages active, in markup: spaces and newlines in a row show as one space
    // or one paragraph break, so the whole run goes, as what shows does. False when there is no
    // such run before the cursor (then Backspace is the usual one).
    function pageBackspace() {
        const at = area.cursorPosition
        const before = area.getText(Math.max(0, at - 400), at)
        let run = 0
        while (run < before.length && " \t\n\u2029".indexOf(before[before.length - 1 - run]) >= 0)
            ++run
        if (run < 2)
            return false
        area.remove(at - run, at)
        return true
    }
    // The keys that edit differently from a plain text editor; true when handled. Enter: on the
    // pages a word processor's (pageEnter); in the source's markup a list goes on (Shift+Enter
    // breaks the line there too). Backspace on the pages takes a whitespace run whole; Esc
    // clears a selection.
    function editKey(event, side, markup) {
        const enter = (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                      && !(event.modifiers & Qt.ControlModifier)
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0
        if (enter && side === "page") {
            pageEnter(shift)
            return true
        }
        if (enter && markup)
            return shift ? breakLine() : listEnter()
        if (side === "page" && markup && event.key === Qt.Key_Backspace && event.modifiers === Qt.NoModifier
                && area.selectionStart === area.selectionEnd)
            return pageBackspace()
        if (event.key === Qt.Key_Escape && area.selectionStart !== area.selectionEnd) {
            area.cursorPosition = area.cursorPosition
            return true
        }
        return false
    }
    function removeSelection() {
        if (area.selectionStart !== area.selectionEnd)
            area.remove(area.selectionStart, area.selectionEnd)
    }
    // A line break (\), the text going on on the next line (at a line's end, that line's own
    // newline is the one after it: another would end the paragraph).
    function breakLine() {
        removeSelection()
        const at = area.cursorPosition
        if (area.getText(at, at + 1) === "\n") {
            area.insert(at, "\\")
            area.cursorPosition = at + 2
        } else {
            area.insert(at, "\\\n")
        }
        return true
    }
    // In a list item, a new item with the same marker (the next number), or on an empty item the
    // list's end; false outside lists.
    function listEnter() {
        const t = area.text
        const at = area.cursorPosition
        const lineStart = t.lastIndexOf("\n", at - 1) + 1
        const lineEnd = t.indexOf("\n", at) < 0 ? t.length : t.indexOf("\n", at)
        const item = /^(\s*)([-+]|\d+\.)\s+/.exec(t.substring(lineStart, lineEnd))
        if (!item || at < lineStart + item[0].length - 1)
            return false
        removeSelection()
        if (t.substring(lineStart, lineEnd).trim() === item[0].trim()) {
            area.remove(lineStart, lineStart + item[0].length) // an empty item: the list ends
            area.insert(area.cursorPosition, "\n")
        } else {
            const number = /^\d+\.$/.test(item[2]) ? (parseInt(item[2]) + 1) + "." : item[2]
            area.insert(area.cursorPosition, "\n" + item[1] + number + " ")
        }
        return true
    }
    // Enter with the pages active, as a word processor's: a new paragraph, or in a list a new
    // item (an empty item ends the list); Shift+Enter breaks the line.
    function pageEnter(lineBreak) {
        if (lineBreak) {
            breakLine()
            return
        }
        if (!listEnter()) {
            removeSelection()
            area.insert(area.cursorPosition, "\n\n")
        }
    }
}
