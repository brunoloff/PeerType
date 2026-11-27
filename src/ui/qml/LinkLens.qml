pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PeerType

// The link card: while the cursor is active on the pages and inside a link, a small card under
// its line shows where the link goes. Typing on the page still edits the link's text; the field
// edits where it goes (Enter applies it, Esc leaves it as it was), Open follows a web address
// and Remove link keeps the text without the link. A label link (<name>) is edited as a label,
// an address as an address: the quotes are the card's business.
Item {
    id: controller
    required property ListView list
    required property var editor // EditorPane
    property bool active: false // the cursor is active on the pages
    property bool suspended: false // another card (the source lens) is open

    property bool isOpen: false
    property string path: ""
    property var link: ({})
    property int page: -1
    property real topPt: 0
    property real notchPt: 0
    property bool applying: false
    readonly property alias cardItem: card
    // Counts the editor's text changes, so that what is read from the text is read again.
    property int revision: 0
    readonly property string target: isOpen && revision >= 0 ? editor.textRange(link.targetStart, link.targetEnd) : ""
    readonly property bool isLabel: target.startsWith("<")
    // Where a label link goes: what the label marks, as compiled (its first text), or else the
    // line that defines the label; null if the project has no such label.
    readonly property var labelTarget: {
        if (!isLabel)
            return null
        const name = target.slice(1, -1)
        const placed = Workspace.carets.labelPlace(name)
        if (placed.path !== undefined)
            return placed
        return Workspace.outline.find(e => e.kind === "label" && e.text === name) ?? null
    }
    readonly property bool bare: isOpen && link.start === link.targetStart && link.end === link.targetEnd

    // The target as shown: an address without its quotes (and escapes), a label as written.
    function shown(written) {
        if (!written.startsWith("\""))
            return written
        return written.slice(1, -1).replace(/\\(.)/g, "$1")
    }
    // The field's text as source: a label as it is, anything else as a quoted string (a bare
    // address stays bare).
    function written(text) {
        const t = text.trim()
        if (bare || (t.startsWith("<") && t.endsWith(">")))
            return t
        return "\"" + t.replace(/\\/g, "\\\\").replace(/"/g, "\\\"") + "\""
    }

    function close() {
        if (!isOpen)
            return
        const refocus = field.activeFocus
        isOpen = false
        if (refocus)
            editor.forceEditorFocus()
    }

    // Opens, follows or closes the card after the cursor, the pages or the side changed.
    function consider() {
        if (applying)
            return
        const cursor = editor.cursorPosition
        if (!active || suspended || Workspace.previewing !== "") {
            close()
            return
        }
        // From the editor's text as it is: the last compile may be a keystroke behind.
        const found = editor.source.linkAt(cursor)
        if (found.start === undefined) {
            close()
            return
        }
        // A selection closes the card, unless it is in where the link goes: the address the
        // toolbar's link selects for typing, which on the pages is typed into the card.
        const addressSelected = editor.hasSelection && editor.selectionStart >= found.targetStart
                                && editor.selectionEnd <= found.targetEnd
        if (editor.hasSelection && !addressSelected) {
            close()
            return
        }
        path = editor.path
        link = found
        isOpen = true
        // The field shows where the link goes now, unless it is being edited.
        if (!field.activeFocus)
            field.text = shown(target)
        place()
        if (addressSelected && !field.activeFocus) {
            field.text = shown(target)
            field.forceActiveFocus()
            field.selectAll()
        }
    }

    // Under the cursor's line, pointing at the cursor.
    function place() {
        const mine = Workspace.carets.carets.find(c => c.mine)
        if (!mine)
            return
        page = mine.page
        notchPt = mine.x
        topPt = mine.top + mine.height
    }

    // Where the link goes, from the field.
    function apply() {
        const now = written(field.text)
        if (now !== target && field.text.trim() !== "") {
            applying = true
            const cursor = editor.cursorPosition
            const shift = now.length - (link.targetEnd - link.targetStart)
            editor.replaceRange(link.targetStart, link.targetEnd, now)
            editor.setCursor(cursor > link.targetStart ? cursor + shift : cursor)
            applying = false
        }
        editor.forceEditorFocus()
    }

    // The link's text stays, without the link.
    function unlink() {
        if (link.bodyStart === undefined)
            return
        const body = editor.textRange(link.bodyStart, link.bodyEnd)
        const cursor = editor.cursorPosition - link.bodyStart
        applying = true
        editor.replaceRange(link.start, link.end, body)
        editor.setCursor(link.start + Math.max(0, Math.min(cursor, body.length)))
        applying = false
        close()
        editor.forceEditorFocus()
    }

    onActiveChanged: consider()
    onSuspendedChanged: consider()
    Connections {
        target: controller.editor
        function onCursorPositionChanged() { controller.consider() }
        function onContentChanged() {
            ++controller.revision
            controller.consider()
        }
        function onPathChanged() { controller.consider() }
    }
    Connections {
        target: Workspace.carets
        function onCaretsChanged() { controller.consider() }
    }

    CardFrame {
        id: card
        list: controller.list
        open: controller.isOpen
        page: controller.page
        notchPt: controller.notchPt
        topPt: controller.topPt
        RowLayout {
            width: card.contentWidth
            spacing: 6
            Icon { name: "link"; size: 15; color: Theme.muted }
            PTextField {
                id: field
                objectName: "linkField"
                Layout.fillWidth: true
                implicitHeight: 28
                mono: true
                placeholderText: controller.isLabel ? "<label>" : "https://"
                Accessible.name: "Where the link goes"
                Keys.onReturnPressed: controller.apply()
                Keys.onEnterPressed: controller.apply()
                Keys.onEscapePressed: {
                    text = controller.shown(controller.target)
                    controller.editor.forceEditorFocus()
                }
            }
            PButton {
                visible: !controller.isLabel
                variant: "ghost"
                iconName: "externalLink"
                implicitWidth: 28
                Accessible.name: "Open the link"
                onClicked: Qt.openUrlExternally(controller.shown(controller.target))
            }
            // A label link: to the place it names, in the source and on the pages.
            PButton {
                visible: controller.isLabel
                enabled: controller.labelTarget !== null
                variant: "ghost"
                text: "Go to"
                Accessible.name: "Go to what the link names"
                onClicked: {
                    const place = controller.labelTarget
                    controller.close()
                    Workspace.jumpTo(place.path, place.position)
                }
            }
            PButton {
                visible: controller.link.bodyStart !== undefined
                variant: "ghost"
                text: "Remove link"
                onClicked: controller.unlink()
            }
        }
    }
}
