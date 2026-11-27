pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PeerType
import "Cards.js" as Cards

// The preview's cards at the cursor: while the pages are active, what the cursor is in (asked
// of the editor's text as it is now) picks a card under the cursor's line: the call inspector,
// the table strip, a reference, citation, figure, footnote or heading-label card, or one that
// says the text is made by code. Typing still goes to the source; a card's own fields take the
// keyboard only when clicked, and give it back when done (Enter or Esc).
Item {
    id: controller
    required property ListView list
    required property var editor // EditorPane
    property bool active: false    // the cursor is active on the pages
    property bool suspended: false // the source lens or the link card is open
    // Where the markers of calls that draw nothing are: placeOf(start) gives {page, x, y}.
    property var markers: null
    signal toggleSide()

    property var info: ({})
    property string kind: ""
    property bool isOpen: false
    property int page: -1
    property real notchPt: 0
    property real topPt: 0
    property bool applying: false
    readonly property alias cardItem: frame
    readonly property alias cardContent: loader.item // for the app's tests
    readonly property var call: info.calls && info.calls.length > 0 ? info.calls[0] : null

    // The project's labels and bibliography keys, to tell references from citations.
    readonly property var labels: Workspace.outline.filter(e => e.kind === "label").map(e => e.text)
    property var bibCache: null
    function bibEntries() {
        if (bibCache === null)
            bibCache = Workspace.bibEntries()
        return bibCache
    }
    Connections {
        target: Workspace
        function onCompiled() { controller.bibCache = null }
    }

    // For the cards: the source, edits to it, and the keyboard back to the editor.
    function textOf(range) { return editor.textRange(range.start, range.end) }
    function applyEdit(edit) {
        applying = true
        editor.replaceRange(edit.from, edit.to, edit.text)
        applying = false
        Qt.callLater(consider)
    }
    function setCursor(position) { editor.setCursor(position) }
    // The keyboard back to the editor. In the pages' own window the card's field lets go of
    // it first, so that the window passes keys on to the editor again.
    function done() {
        frame.releaseFocus()
        editor.forceEditorFocus()
    }
    function toSource() { close(); toggleSide() }

    function close() {
        if (!isOpen)
            return
        const refocus = frame.activeFocusInside()
        isOpen = false
        kind = ""
        if (refocus)
            done()
    }

    // Opens, follows or closes the card after the cursor, the text or the side changed.
    function consider() {
        if (applying)
            return
        if (!active || suspended || Workspace.previewing !== "" || editor.hasSelection) {
            close()
            return
        }
        const found = editor.source.inspect(editor.cursorPosition)
        const keys = found.reference ? bibEntries().map(e => e.key) : []
        const chosen = Cards.chooseCard(found, labels, keys)
        if (chosen === "") {
            close()
            return
        }
        // Another kind of card: the one shown goes first, so that it never reads a place that
        // is not its kind's.
        if (chosen !== kind)
            kind = ""
        info = found
        kind = chosen
        isOpen = true
        place()
    }

    // Under the cursor's line; for a call that draws nothing, under its marker; for a call's
    // inspector or a figure, under all of the call on the cursor's page (a block's bottom
    // edge), so that the card does not cover what it edits.
    function place() {
        const spacer = call && ["v", "h", "pagebreak", "colbreak"].includes(call.name) && markers
                       ? markers.placeOf(call.range.start) : null
        if (spacer) {
            page = spacer.page
            notchPt = spacer.x
            topPt = spacer.y
            return
        }
        const mine = Workspace.carets.carets.find(c => c.mine)
        if (!mine)
            return
        page = mine.page
        notchPt = mine.x
        topPt = mine.top + mine.height
        if (call && (kind === "inspector" || kind === "figure")) {
            const areas = Workspace.carets.areasOf(editor.path, call.range.start, call.range.end)
                .filter(a => a.page === mine.page)
            if (areas.length > 0)
                topPt = Math.max(topPt, ...areas.map(a => a.y + a.height))
        }
    }

    onActiveChanged: consider()
    onSuspendedChanged: consider()
    Connections {
        target: controller.editor
        function onCursorPositionChanged() { controller.consider() }
        function onPathChanged() { controller.consider() }
        function onContentChanged() { if (controller.isOpen) Qt.callLater(controller.consider) }
    }
    Connections {
        target: Workspace.carets
        function onCaretsChanged() { if (controller.isOpen) controller.place() }
    }

    CardFrame {
        id: frame
        list: controller.list
        open: controller.isOpen
        page: controller.page
        notchPt: controller.notchPt
        topPt: controller.topPt
        preferredWidth: controller.kind === "table" ? 520 : 420
        function activeFocusInside() {
            for (let item = Window.activeFocusItem; item; item = item.parent)
                if (item === frame)
                    return true
            return false
        }
        function releaseFocus() {
            if (activeFocusInside())
                Window.activeFocusItem.focus = false
        }
        Loader {
            id: loader
            width: frame.contentWidth
            sourceComponent: {
                switch (controller.kind) {
                case "inspector": return inspector
                case "table": return table
                case "ref": return reference
                case "cite": return citation
                case "figure": return figure
                case "footnote": return footnote
                case "label": return label
                case "generated": return generated
                default: return null
                }
            }
        }
    }

    Component {
        id: inspector
        CallInspector {
            host: controller
            call: controller.call
            // Unfolded at once for calls with nothing written on the page (#v, #pagebreak).
            expanded: ["v", "h", "pagebreak", "colbreak"].includes(controller.call.name)
        }
    }
    Component { id: table; TableStrip { host: controller; info: controller.info; cursor: controller.editor.cursorPosition } }
    Component { id: reference; RefCard { host: controller; reference: controller.info.reference; call: controller.call } }
    Component { id: citation; CiteCard { host: controller; reference: controller.info.reference; entries: controller.bibEntries() } }
    Component { id: figure; FigureCard { host: controller; info: controller.info } }
    Component { id: footnote; FootnoteCard { host: controller; call: controller.call } }
    Component {
        id: label
        RowLayout {
            spacing: 6
            UiText { text: "Heading"; color: Theme.muted; font.pixelSize: Theme.small }
            LabelField { Layout.fillWidth: true; editor: controller.editor; labelled: controller.info.labelled }
        }
    }
    Component { id: generated; GeneratedCard { host: controller; info: controller.info } }
}
