import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType

// The editor for one file: the margin with line numbers and authors, the text with others'
// cursors and any merge conflicts, completions, and the status strip under it. The cursor is
// shared with the pages: it blinks here only while this side is the active one (side), and
// while the pages are, Up and Down move by the pages' lines (verticalMove).
Rectangle {
    id: pane
    color: Theme.surface
    property alias path: binding.path
    // The text's structure for the preview's cards: inspect(position), spacers(), setRules().
    readonly property TypstEditor source: binding
    property int nextConflict: 0
    // Read again when the selection changes too: select all moves the cursor without saying so.
    readonly property int cursorPosition: area.selectionStart >= 0 && area.selectionEnd >= 0 ? area.cursorPosition : 0
    property string side: "source" // where the cursor is active: "source" or "page"
    property bool nameShown: false // my name by the cursor, for a moment after a switch

    // Ctrl+Enter: the other side becomes the active one.
    signal toggleSideRequested()
    // A click here: this side becomes active, or with Ctrl the pages.
    signal sideRequested(string side)
    // While the pages are active, the arrows, Home and End move as the pages show the text
    // (the preview does it): Up and Down by the pages' lines, Left and Right to where the
    // cursor visibly moves, Home and End to the ends of the pages' line.
    signal verticalMove(int direction, bool select)
    signal horizontalMove(int direction, bool select)
    signal lineEdge(int direction, bool select)
    // PgUp (-1) and PgDown (1) while the pages are the active side: a screen of the pages.
    signal screenMove(int direction, bool select)
    // The text changed (by anyone).
    signal contentChanged()

    function textRange(from, to) { return area.getText(Math.max(0, from), Math.min(to, area.length)) }
    function replaceRange(from, to, text) { binding.replaceRange(from, to, text) }
    readonly property bool hasSelection: area.selectionStart !== area.selectionEnd
    readonly property int selectionStart: area.selectionStart
    readonly property int selectionEnd: area.selectionEnd
    readonly property int length: area.length
    // Selects from anchor to the cursor at position (which may come first).
    function select(anchor, position) { area.select(anchor, position) }
    function setCursor(position) { area.cursorPosition = Math.max(0, Math.min(position, area.length)) }
    function moveCursor(position, select) {
        if (select)
            area.moveCursorSelection(position, TextEdit.SelectCharacters)
        else
            setCursor(position)
    }
    function ensureCursorVisible() {
        const r = area.positionToRectangle(area.cursorPosition)
        if (r.y < flick.contentY || r.y + r.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(r.y - flick.height / 3, flick.contentHeight - flick.height))
    }
    // PgUp and PgDown in the source: the view and the cursor a screen up or down, the cursor
    // keeping its place in the view.
    function screenStep(direction, select) {
        const r = area.positionToRectangle(area.cursorPosition)
        const step = Math.max(r.height, flick.height - 2 * r.height)
        const y = r.y + r.height / 2 + direction * step
        const target = y < 0 ? 0 : y > area.contentHeight ? area.length : area.positionAt(r.x, y)
        flick.contentY = Math.max(0, Math.min(flick.contentY + direction * step, flick.contentHeight - flick.height))
        moveCursor(target, select)
    }
    // The cursor keys that move differently from a plain text editor; true when handled.
    function moveKey(event) {
        const control = (event.modifiers & Qt.ControlModifier) !== 0
        const select = (event.modifiers & Qt.ShiftModifier) !== 0
        const vertical = event.key === Qt.Key_Up || event.key === Qt.Key_Down
        const direction = event.key === Qt.Key_Down || event.key === Qt.Key_Right || event.key === Qt.Key_End
                          || event.key === Qt.Key_PageDown ? 1 : -1
        if ((event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown) && !control) {
            if (side === "page")
                screenMove(direction, select)
            else
                screenStep(direction, select)
            return true
        }
        if (vertical && control)
            paragraphMove(direction, select)
        else if (side !== "page" || control)
            return false
        else if (vertical)
            verticalMove(direction, select)
        else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
            horizontalMove(direction, select)
        else if (event.key === Qt.Key_Home || event.key === Qt.Key_End)
            lineEdge(direction, select)
        else
            return false
        return true
    }
    readonly property TextEdit textArea: area
    readonly property SourceText sourceText: SourceText { area: pane.textArea }
    function unitBounds(position, unit) { return sourceText.unitBounds(position, unit) }
    function paragraphMove(direction, select) { sourceText.paragraphFrom(direction, select) }
    // Whole words or lines from the one at anchor to the one at position (a double or triple
    // click, then a drag), with the keyboard here.
    function selectUnits(anchor, position, unit) {
        const a = unitBounds(anchor, unit)
        const b = unitBounds(position, unit)
        if (position >= anchor)
            area.select(a.from, b.to)
        else
            area.select(a.to, b.from)
        area.forceActiveFocus()
        ensureCursorVisible()
    }
    function selectUnitAt(position, unit) { selectUnits(position, position, unit) }
    // The selection's other end (the cursor when nothing is selected).
    readonly property int anchorPosition: area.selectionStart === area.cursorPosition ? area.selectionEnd : area.selectionStart
    readonly property bool canPaste: area.canPaste
    readonly property string selectedText: area.selectedText
    function selectAll() { area.selectAll() }
    // Ctrl+plus, Ctrl+minus and Ctrl+wheel with the source active: the editor's font size.
    function zoomBy(steps) {
        const size = Workspace.settings.editorFontSize + Math.round(steps)
        Workspace.settings.editorFontSize = Math.max(9, Math.min(32, size))
    }
    // The toolbar: the styles where the cursor (or the selection's start) is, kept up to date
    // shortly after each move or edit, and its commands, which edit the source in one go.
    property var styles: ({})
    function refreshStyles() { binding.requestStyles(Math.min(area.selectionStart, area.cursorPosition)) }
    function format(command) {
        const selection = binding.format(command, area.selectionStart, area.selectionEnd)
        if (selection.start !== undefined)
            area.select(selection.start, selection.end)
        area.forceActiveFocus()
        refreshStyles()
    }
    // Inserts text at the cursor (over the selection), with the cursor `cursor` characters in.
    function insertAt(text, cursor) {
        const at = area.selectionStart
        binding.replaceRange(at, area.selectionEnd, text)
        area.cursorPosition = at + cursor
        area.forceActiveFocus()
    }
    // On a paragraph of its own: a blank line before (unless at a paragraph's start) and after.
    function insertBlock(text, cursor) {
        const t = area.text
        const at = area.selectionStart
        const before = at === 0 || t.substring(at - 2, at) === "\n\n" ? "" : t[at - 1] === "\n" ? "\n" : "\n\n"
        insertAt(before + text + "\n\n", before.length + cursor)
    }
    function insertReference() {
        insertAt("@", 1)
        Workspace.complete(binding.path, area.cursorPosition, true) // the labels to choose from
    }
    function insertTable() {
        const table = "#table(\n  columns: 2,\n  [], [],\n  [], [],\n)"
        insertBlock(table, table.indexOf("[]") + 1)
    }
    function insertFigure(image) {
        const figure = "#figure(\n  image(\"" + image + "\"),\n  caption: [],\n)"
        insertBlock(figure, figure.indexOf("caption: [") + "caption: [".length)
    }
    // Reading the styles parses the file: in a long one that is worth doing once typing pauses.
    Timer { id: stylesTimer; interval: area.length > 50000 ? 150 : 40; onTriggered: pane.refreshStyles() }
    function lineOf(position) { return binding.lineColumn(position).line }
    function indexOf(text, from) { return area.text.indexOf(text, from) }
    readonly property bool editorFocused: area.activeFocus

    function forceEditorFocus() { area.forceActiveFocus() }
    function showPosition(position) {
        area.cursorPosition = Math.min(position, area.length)
        area.forceActiveFocus()
        const r = area.positionToRectangle(area.cursorPosition)
        flick.contentY = Math.max(0, Math.min(r.y - flick.height / 3, flick.contentHeight - flick.height))
    }
    function showProblems() { problems.open() }
    // A selection made elsewhere (on the pages), from anchor to the cursor at position.
    function selectRange(anchor, position) {
        area.select(anchor, position)
        const r = area.positionToRectangle(position)
        if (r.y < flick.contentY || r.y + r.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(r.y - flick.height / 3, flick.contentHeight - flick.height))
    }
    // Selects from the first occurrence of text to the end of the first occurrence of until
    // after it (or of text), or puts the cursor at text's end (for screenshots).
    function selectText(text, cursorOnly, until) {
        const at = area.text.indexOf(text)
        if (at < 0)
            return
        const stop = until ? area.text.indexOf(until, at) + until.length : at + text.length
        if (cursorOnly)
            area.cursorPosition = stop
        else
            area.select(at, stop)
        area.forceActiveFocus()
    }
    function undo() { area.undo() }
    function redo() { area.redo() }
    function cut() { area.cut() }
    function copy() { area.copy() }
    function paste() { area.paste() }

    TypstEditor {
        id: binding
        document: area.textDocument
        onPathChanged: pane.reportCursor()
        onStylesFound: found => pane.styles = found
    }

    // The cursor and the selection's other end, for the preview and the session.
    function reportCursor() {
        Workspace.carets.setCursor(binding.path, area.cursorPosition,
                                   area.selectionStart === area.cursorPosition ? area.selectionEnd : area.selectionStart)
    }

    Connections {
        target: Workspace
        function onCompletionsReady(path, position, from, items) {
            if (path !== binding.path || position !== area.cursorPosition)
                return
            const shown = completions.matching(items, area.getText(from, position))
            if (shown.length === 0)
                return
            completions.from = from
            completions.items = shown
            completions.askedAt = position
            completions.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ConflictBanner {
            Layout.fillWidth: true
            visible: binding.conflicts.length > 0
            conflicts: binding.conflicts
            onNextRequested: {
                pane.nextConflict = (pane.nextConflict + 1) % binding.conflicts.length
                pane.showPosition(binding.conflicts[pane.nextConflict].start)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            EditorGutter {
                id: gutter
                Layout.fillHeight: true
                Layout.preferredWidth: 26 + Math.max(2, String(area.lineCount).length) * fontMetrics.averageCharacterWidth
                document: area.textDocument
                contentY: flick.contentY
                textTop: area.topPadding
                font: area.font
                currentLine: binding.lineColumn(area.cursorPosition).line
                lineColors: Workspace.settings.authorMargin ? binding.lineColors.map(i => i >= 0 ? Theme.personColor(i) : "") : []
                FontMetrics { id: fontMetrics; font: area.font }
            }

            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                TextArea {
                    id: area
                    enabled: binding.path !== ""
                    font.family: Theme.monoFont
                    font.pixelSize: Workspace.settings.editorFontSize
                    color: Theme.ink
                    selectionColor: Theme.accentBg
                    selectedTextColor: Theme.ink
                    selectByMouse: true
                    persistentSelection: true
                    wrapMode: Workspace.settings.wrapLines ? TextEdit.Wrap : TextEdit.NoWrap
                    // Wrapping again after not: back to the view's width (the width grown for the
                    // longest line would stay).
                    width: Workspace.settings.wrapLines ? scroll.availableWidth : Math.max(implicitWidth, scroll.availableWidth)
                    tabStopDistance: 4 * fontMetrics.averageCharacterWidth
                    leftPadding: 8
                    rightPadding: 16
                    topPadding: 12
                    bottomPadding: 40
                    background: null
                    placeholderText: binding.path === "" ? "Choose a file on the left." : ""
                    placeholderTextColor: Theme.faint

                    Keys.onPressed: event => {
                        if (completions.visible) {
                            if (event.key === Qt.Key_Down) { completions.move(1); event.accepted = true }
                            else if (event.key === Qt.Key_Up) { completions.move(-1); event.accepted = true }
                            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Tab) { completions.apply(); event.accepted = true }
                            else if (event.key === Qt.Key_Escape) { completions.close(); event.accepted = true }
                        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                                   && (event.modifiers & Qt.ControlModifier)) {
                            pane.toggleSideRequested()
                            event.accepted = true
                        } else if (pane.sourceText.editKey(event, pane.side, pane.styles.mode === "markup")) {
                            event.accepted = true
                        } else if (pane.moveKey(event)) {
                            event.accepted = true
                        } else if (event.key === Qt.Key_Space && (event.modifiers & Qt.ControlModifier)) {
                            Workspace.complete(binding.path, cursorPosition, true)
                            event.accepted = true
                        }
                    }
                    onPressed: event => pane.sideRequested((event.modifiers & Qt.ControlModifier) ? "page" : "source")
                    // The cursor blinks only while this is the active side.
                    cursorDelegate: Item {
                        width: 2
                        visible: pane.side === "page" || area.activeFocus
                        Rectangle {
                            id: bar
                            width: 2
                            height: parent.height
                            color: Theme.ink
                            opacity: pane.side === "source" ? 1 : 0.4
                            SequentialAnimation on visible {
                                id: blink
                                running: pane.side === "source" && area.activeFocus
                                loops: Animation.Infinite
                                PropertyAction { value: true }
                                PauseAnimation { duration: 530 }
                                PropertyAction { value: false }
                                PauseAnimation { duration: 530 }
                                onRunningChanged: if (!running) bar.visible = true
                            }
                            Connections {
                                target: area
                                function onCursorPositionChanged() { if (blink.running) blink.restart() }
                            }
                        }
                        // My name, for a moment after the active side changes.
                        Rectangle {
                            visible: pane.nameShown
                            x: -1
                            y: -height + 1
                            width: myName.implicitWidth + 8
                            height: myName.implicitHeight + 2
                            radius: 3
                            color: Theme.personColor(Workspace.session.myColor)
                            UiText {
                                id: myName
                                anchors.centerIn: parent
                                text: Workspace.settings.shownName
                                color: "white"
                                font.pixelSize: Theme.caption
                            }
                        }
                    }
                    onCursorPositionChanged: { pane.reportCursor(); stylesTimer.restart() }
                    onSelectionStartChanged: pane.reportCursor()
                    onSelectionEndChanged: pane.reportCursor()
                    onTextChanged: {
                        pane.contentChanged()
                        stylesTimer.restart()
                    }
                    // Typing (not the colouring's formatting passes, which also count as text
                    // changes) closes completions, and a "#" asks for them. The length can change
                    // a little after an edit made here (a toolbar insert asking for completions):
                    // that does not close them while the cursor is where they were asked for.
                    onLengthChanged: {
                        if (completions.visible && cursorPosition !== completions.askedAt)
                            completions.close()
                        // Asked once the edit has reached the compiler (it hears of it after
                        // this), else the completions are for the text without the "#".
                        if (activeFocus && cursorPosition > 0 && getText(cursorPosition - 1, cursorPosition) === "#") {
                            const at = cursorPosition
                            Qt.callLater(() => Workspace.complete(binding.path, at, false))
                        }
                    }

                    RemoteCursors { anchors.fill: parent; editor: area; path: binding.path }
                    // The right button: the edit menu (Cut, Copy, Paste, Select all).
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: point => editMenu.popup(area, point.position.x, point.position.y)
                    }
                    // Scrolling: four lines a notch (Qt's own step is slow in a long text); a
                    // touchpad's movement as it is.
                    WheelHandler {
                        acceptedModifiers: Qt.NoModifier
                        onWheel: event => {
                            const delta = event.pixelDelta.y !== 0 ? event.pixelDelta.y
                                        : event.angleDelta.y / 120 * 4 * fontMetrics.height
                            const highest = Math.max(0, pane.flick.contentHeight - pane.flick.height)
                            pane.flick.contentY = Math.max(0, Math.min(pane.flick.contentY - delta, highest))
                        }
                    }
                    // Fine-grained wheels and touchpads send parts of a notch: they add up to steps.
                    WheelHandler {
                        property real pending: 0
                        acceptedModifiers: Qt.ControlModifier
                        onWheel: event => {
                            pending += event.angleDelta.y / 120
                            const steps = Math.trunc(pending)
                            if (steps !== 0) {
                                pending -= steps
                                pane.zoomBy(steps)
                            }
                        }
                    }

                    Repeater {
                        model: binding.conflicts
                        delegate: ConflictCard {
                            editor: area
                            onResolve: (index, choice) => binding.resolveConflict(index, choice)
                        }
                    }
                }
            }
        }

        StatusStrip {
            Layout.fillWidth: true
            position: binding.lineColumn(area.cursorPosition)
            onProblemsRequested: problems.open()
        }
    }
    readonly property Flickable flick: scroll.contentItem as Flickable

    Problems {
        id: problems
        x: 8
        y: pane.height - height - 34
        width: Math.min(560, pane.width - 16)
        onChosen: (path, position) => window.openFile(path, position)
    }

    EditContextMenu { id: editMenu; editor: pane }
    readonly property alias contextMenu: editMenu // for the app's tests
    readonly property alias completionPopup: completions
    readonly property alias problemsPopup: problems

    CompletionPopup {
        id: completions
        x: area.cursorRectangle.x + area.leftPadding + gutter.width
        y: area.cursorRectangle.y + area.cursorRectangle.height + area.topPadding - flick.contentY
           + (binding.conflicts.length > 0 ? 36 : 0)
        onApplied: (from, apply) => area.cursorPosition = binding.applyCompletion(from, area.cursorPosition, apply)
    }
}
