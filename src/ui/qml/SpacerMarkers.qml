import QtQuick
import PeerType

// Where the pages show the calls that draw nothing (#v, #h, #pagebreak, #colbreak): a small
// marker in the left margin at the place each one is, so that the cursor can get to them on
// the pages. places: [{page, x, y, start, name}] in points; while the pages are active only.
Item {
    id: markers
    required property var editor // EditorPane
    property bool active: false
    property var places: []

    // The marker of the call starting at start: {page, x, y}, or null.
    function placeOf(start) {
        const found = places.find(p => p.start === start)
        return found ? { page: found.page, x: found.x, y: found.y + 12 } : null
    }
    // The marker at a point on a page (points), or null.
    function hit(page, x, y) {
        return places.find(p => p.page === page && x >= p.x - 2 && x <= p.x + 30 && y >= p.y - 2 && y <= p.y + 12) || null
    }
    function refresh() {
        if (!active) {
            places = []
            return
        }
        const found = []
        for (const call of editor.source.spacers()) {
            const caret = Workspace.carets.caretAt(editor.path, call.range.start)
            if (caret.page !== undefined)
                found.push({ page: caret.page, x: 16, y: caret.top + (call.name === "h" ? 0 : caret.height), start: call.range.start, name: call.name })
        }
        places = found
    }

    onActiveChanged: refresh()
    Connections {
        target: Workspace.carets
        function onCaretsChanged() { soon.restart() }
    }
    Connections {
        target: Workspace
        function onCompiled() { soon.restart() }
    }
    Connections {
        target: markers.editor
        function onPathChanged() { soon.restart() }
    }
    Timer { id: soon; interval: 120; onTriggered: markers.refresh() }
}
