import QtQuick
import PeerType

// A small window into the source under an equation, while the cursor is active on the pages: the
// equation's text, editable, with the cursor in it. The preview keeps it in step with the editor
// (load, then edited / selectionMoved). Leaving: the arrows past its ends (with Shift, taking the
// selection along), Up or Down past its first or last line (on to the pages' line above or
// below), Esc (to after the equation) or Ctrl+Enter (to the source). A notch points at the
// cursor on the page.
Item {
    id: lens
    // Where the notch points, from the lens's left edge.
    property real notchX: 24
    property int line: 1
    property string file: ""
    property string error: "" // a compile error inside the equation, shown in the footer
    // Display math's label, edited in the lens (LabelField): the editor and the equation's
    // place as TypstEditor.inspect gives it, or null for none.
    property var editor: null
    property var labelled: null

    readonly property alias cursorPosition: edit.cursorPosition
    readonly property alias text: edit.text
    readonly property bool hasFocus: edit.activeFocus
    // The selection's other end (the cursor when nothing is selected).
    readonly property int anchor: edit.selectionStart === edit.cursorPosition ? edit.selectionEnd : edit.selectionStart

    // The text changed by typing here, and where the cursor ended up.
    signal edited(string text, int cursor)
    signal selectionMoved(int anchor, int cursor)
    // Leaving: to the "start" or "end" of the equation, "up" or "down" a line of the pages, or
    // "toggle" for Ctrl+Enter; select keeps the selection's other end where it is.
    signal leave(string where, bool select)

    property bool loading: false
    // The text last loaded or typed: the colouring's formatting passes change nothing else.
    property string shown: ""
    function load(text, cursor) {
        loading = true
        shown = text
        edit.text = text
        edit.cursorPosition = Math.max(0, Math.min(cursor, text.length))
        loading = false
        edit.forceActiveFocus()
    }
    // Back into the lens at a cursor position, keeping its text.
    function focusAt(cursor) {
        loading = true
        edit.cursorPosition = Math.max(0, Math.min(cursor, edit.length))
        loading = false
        edit.forceActiveFocus()
    }

    implicitHeight: card.y + card.height

    // The notch: a square turned on its corner, half of it showing above the card.
    Rectangle {
        x: Math.max(12, Math.min(lens.width - 22, lens.notchX - 5))
        y: 1
        width: 10
        height: 10
        rotation: 45
        color: Theme.surface
        border.width: 1
        border.color: card.border.color
    }
    Rectangle {
        id: card
        y: 6
        width: parent.width
        height: column.height + 2
        radius: 8
        color: Theme.surface
        border.width: 1
        border.color: lens.error !== "" ? Theme.dangerBorder : Theme.borderStrong
        clip: true

        // Inside the border, so that nothing paints over it.
        Column {
            id: column
            x: 1
            y: 1
            width: parent.width - 2
            Row {
                x: 10
                width: parent.width - 20
                topPadding: 7
                bottomPadding: 6
                spacing: 8
                UiText {
                    id: lineLabel
                    text: lens.line
                    color: Theme.faint
                    font.pixelSize: Theme.caption
                    anchors.baseline: edit.baseline
                }
                TextEdit {
                    id: edit
                    width: parent.width - lineLabel.width - 8
                    font.family: Theme.monoFont
                    font.pixelSize: Workspace.settings.editorFontSize - 1
                    color: Theme.ink
                    selectionColor: Theme.accentBg
                    selectedTextColor: Theme.ink
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    TypstColours { document: edit.textDocument }
                    cursorDelegate: Rectangle {
                        width: 2
                        color: Theme.personColor(Workspace.session.myColor)
                        visible: edit.activeFocus
                        SequentialAnimation on opacity {
                            running: edit.activeFocus
                            loops: Animation.Infinite
                            PropertyAction { value: 1 }
                            PauseAnimation { duration: 530 }
                            PropertyAction { value: 0 }
                            PauseAnimation { duration: 530 }
                        }
                    }
                    onTextChanged: {
                        if (lens.loading || text === lens.shown)
                            return
                        lens.shown = text
                        lens.edited(text, cursorPosition)
                    }
                    onCursorPositionChanged: if (!lens.loading) lens.selectionMoved(lens.anchor, cursorPosition)
                    onSelectionStartChanged: if (!lens.loading) lens.selectionMoved(lens.anchor, cursorPosition)
                    onSelectionEndChanged: if (!lens.loading) lens.selectionMoved(lens.anchor, cursorPosition)
                    Keys.onPressed: event => {
                        const select = (event.modifiers & Qt.ShiftModifier) !== 0
                        const control = (event.modifiers & Qt.ControlModifier) !== 0
                        const collapsed = selectionStart === selectionEnd
                        const firstLine = positionToRectangle(cursorPosition).y < 2
                        const lastLine = positionToRectangle(cursorPosition).y >= positionToRectangle(length).y
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && control)
                            lens.leave("toggle", false)
                        else if (event.key === Qt.Key_Escape)
                            lens.leave("end", false)
                        else if (event.key === Qt.Key_Left && !control && cursorPosition === 0 && (select || collapsed))
                            lens.leave("start", select)
                        else if (event.key === Qt.Key_Right && !control && cursorPosition === length && (select || collapsed))
                            lens.leave("end", select)
                        else if (event.key === Qt.Key_Up && !control && firstLine)
                            lens.leave("up", select)
                        else if (event.key === Qt.Key_Down && !control && lastLine)
                            lens.leave("down", select)
                        else
                            return
                        event.accepted = true
                    }
                }
            }
            LabelField {
                visible: lens.labelled !== null && lens.editor !== null
                x: 10
                width: parent.width - 20
                height: visible ? implicitHeight + 6 : 0
                editor: lens.editor
                labelled: lens.labelled
            }
            // The footer: where this is and how to leave, or the error.
            Rectangle {
                width: parent.width
                height: 1
                color: lens.error !== "" ? Theme.dangerBorder : Theme.border
                opacity: lens.error !== "" ? 0.5 : 1
            }
            Item {
                width: parent.width
                height: 22
                // The error's tint, with the card's rounded bottom corners.
                Rectangle {
                    visible: lens.error !== ""
                    anchors.fill: parent
                    radius: 7
                    color: Theme.dangerBg
                    Rectangle { width: parent.width; height: parent.radius; color: parent.color }
                }
                Row {
                    visible: lens.error === ""
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 10
                    UiText { text: lens.file; color: Theme.faint; font.pixelSize: Theme.caption; anchors.verticalCenter: parent.verticalCenter; width: parent.width - hints.width - 10; elide: Text.ElideRight }
                    UiText { id: hints; text: "Esc closes     Ctrl+Enter to source"; color: Theme.faint; font.pixelSize: Theme.caption; anchors.verticalCenter: parent.verticalCenter }
                }
                Row {
                    visible: lens.error !== ""
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 6
                    Icon { name: "alertCircle"; size: 13; color: Theme.dangerText; anchors.verticalCenter: parent.verticalCenter }
                    UiText { text: lens.error; color: Theme.dangerText; font.pixelSize: Theme.caption; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 19 - lastGood.width - 12; elide: Text.ElideRight }
                    UiText { id: lastGood; text: "showing the last good version"; color: Theme.dangerText; opacity: 0.75; font.pixelSize: Theme.caption; anchors.verticalCenter: parent.verticalCenter }
                }
            }
        }
    }
}
