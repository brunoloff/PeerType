import QtQuick
import PeerType

// Moving the cursor while the pages are the active side, as the pages show the text rather than
// as the source has it. Left and Right step to the next place the cursor visibly moves to (over
// markup and code that draw nothing), stopping on entering an equation so that its lens opens.
// Up and Down go a line of the pages up or down (an equation counting as one line), keeping the
// column they started from; Home and
// End go to the ends of the pages' line. With select, the selection's other end stays.
QtObject {
    id: motion
    required property var editor // EditorPane
    // Up or Down onto text from another file (an included one, or the file including this one):
    // the cursor goes on there, in that file.
    signal crossFile(string path, int position)

    property real stickyX: -1
    property bool moving: false

    readonly property Connections forget: Connections {
        target: motion.editor
        // Any other move ends a run of Up and Down.
        function onCursorPositionChanged() {
            if (!motion.moving) {
                motion.stickyX = -1
                motion.onPage = -1
            }
        }
    }

    // The page the cursor was last moved to here: text shown on several pages (a table's repeated
    // header) is taken there.
    property int onPage: -1
    function moveTo(position, select, page) {
        if (page !== undefined)
            onPage = page
        moving = true
        editor.moveCursor(position, select)
        moving = false
    }
    function caret(position) { return Workspace.carets.caretNear(editor.path, position, onPage) }
    function samePlace(a, b) {
        if (a.page === undefined || b.page === undefined)
            return a.page === b.page
        return a.page === b.page && Math.abs(a.x - b.x) < 0.3 && Math.abs(a.top - b.top) < 0.3
    }

    function horizontal(direction, select) {
        if (!select && editor.hasSelection) { // a selection collapses to its side first
            editor.setCursor(direction < 0 ? editor.selectionStart : editor.selectionEnd)
            return
        }
        const from = editor.cursorPosition
        const position = nextPlace(from, direction, select)
        if (position !== from)
            moveTo(position, select)
    }
    // The next position from `from` where the cursor visibly moves: on text, passing over code
    // (a link's #link(…)[ shows nothing, and the cursor in it would only stand at the nearest
    // text), unless there is no text within reach (then a character on); or the edge of an
    // equation, whose lens takes over.
    function nextPlace(from, direction, select) {
        const here = caret(from)
        let fallback = -1
        for (let position = from + direction, step = 0;
             step < 64 && position >= 0 && position <= editor.length; position += direction, ++step) {
            if (!select && Workspace.carets.equationAt(editor.path, position).start !== undefined)
                return position
            const k = caret(position)
            if (samePlace(k, here))
                continue
            if (k.exact)
                return position
            if (fallback < 0)
                fallback = position
        }
        if (fallback >= 0)
            return fallback
        // Deep in code, with no text within reach: on through the code a character at a time.
        return Math.max(0, Math.min(from + direction, editor.length))
    }

    // The place ({path, position, page}) a line of the pages below (direction 1) or above (-1)
    // the cursor, or null when there is none. It may be in another file (text from an included
    // file, or around it) or on another page. "Below" is as the pages show it, not as the source
    // has it: a table's header repeated on each page comes after the rows above it there.
    function lineFrom(direction) {
        const c = caret(editor.cursorPosition)
        if (c.page === undefined)
            return null
        if (stickyX < 0)
            stickyX = c.x
        // Further and further from the cursor's line until the nearest text is on another one:
        // past a tall equation, a figure or a heading's space if need be, then on other pages.
        const stride = Math.max(2.5, c.height * 0.45)
        const height = Workspace.carets.pageHeight(c.page)
        for (let y = c.top + c.height * (direction > 0 ? 0.6 : 0.4) + direction * stride;
             y >= 0 && y <= height; y += direction * stride) {
            const found = placeOn(c.page, y, c, direction)
            if (found)
                return found
        }
        for (let page = c.page + direction, n = 0; n < 3 && page >= 0; page += direction, ++n) {
            const bottom = Workspace.carets.pageHeight(page)
            for (let y = direction > 0 ? 0 : bottom; y >= 0 && y <= bottom; y += direction * c.height) {
                const found = placeOn(page, y, c, direction)
                if (found)
                    return found
            }
        }
        return null
    }
    // The text at a point of a page if it is on a line beyond the cursor's (c), else null.
    function placeOn(page, y, c, direction) {
        const found = Workspace.carets.positionAt(page, stickyX, y)
        if (found.path === undefined)
            return null
        const place = { path: found.path, position: found.position, page: page }
        if (found.path !== editor.path)
            return place
        const now = editor.cursorPosition
        // An equation counts as one line, limits and fractions and all: out of it, not within.
        const inside = Workspace.carets.equationAt(editor.path, now)
        if (found.position === now
                || inside.start !== undefined && found.position >= inside.start && found.position <= inside.end)
            return null
        if (page !== c.page)
            return place
        // Another line when the middles are apart by half the taller caret: a subscript's
        // caret, low and short, is on the same line as the text beside it.
        const k = Workspace.carets.caretNear(editor.path, found.position, page)
        const apart = (k.top + k.height / 2) - (c.top + c.height / 2)
        return k.page === page && direction * apart > Math.max(c.height, k.height) * 0.5 ? place : null
    }

    function vertical(direction, select) {
        const target = lineFrom(direction)
        if (!target)
            return
        if (target.path === editor.path)
            moveTo(target.position, select, target.page)
        else if (!select) // a selection stays within its file
            crossFile(target.path, target.position)
    }

    // Home (-1) and End (1): the start or end of the pages' line the cursor is on.
    function lineEdge(direction, select) {
        const c = caret(editor.cursorPosition)
        if (c.page === undefined)
            return
        const found = Workspace.carets.positionAt(c.page, direction < 0 ? -1e6 : 1e6, c.top + c.height / 2)
        if (found.path === editor.path && found.position !== editor.cursorPosition)
            moveTo(found.position, select)
    }
}
