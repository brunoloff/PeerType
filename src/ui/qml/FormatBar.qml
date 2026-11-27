import QtQuick
import QtQuick.Templates as T
import PeerType

// The formatting toolbar under the top bar: the paragraph's style, then text styles, lists,
// math and what can be inserted. Each button shows whether its style is on where the cursor
// is, and fades where it does not apply (in code, say, or in math, where only math's own
// buttons work). It edits the source, whichever side is active.
Rectangle {
    id: bar
    required property var editor // EditorPane
    signal figureRequested()

    readonly property var s: editor.styles
    readonly property string mode: s.mode !== undefined ? s.mode : "markup"
    readonly property bool markup: mode === "markup"
    readonly property string paragraphStyle: s.heading > 0 ? "Heading " + s.heading
                                           : s.list === 1 ? "Bullet list"
                                           : s.list === 2 ? "Numbered list"
                                           : s.quote ? "Quote" : "Body text"

    implicitHeight: 40
    color: Theme.surface
    clip: true // in a narrow window, the last buttons are cut off rather than overlapping

    component Separator: Item {
        width: 9
        height: 28
        Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: Theme.border }
    }

    Row {
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        // The paragraph's style, as a menu of the styles a paragraph can have.
        T.AbstractButton {
            id: styleButton
            width: 138
            height: 28
            enabled: bar.markup
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            opacity: enabled ? 1 : 0.32
            onClicked: styleMenu.popup(styleButton, 0, height + 4)
            background: Rectangle {
                radius: 6
                color: styleMenu.visible || styleButton.down ? Theme.neutral
                     : styleButton.hovered ? Theme.hover : "transparent"
                border.width: 1
                border.color: Theme.border
            }
            contentItem: Item {
                UiText {
                    x: 10
                    width: parent.width - 34
                    anchors.verticalCenter: parent.verticalCenter
                    text: bar.paragraphStyle
                    elide: Text.ElideRight
                }
                Icon {
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    name: "chevronDown"
                    size: 14
                    color: Theme.muted
                }
            }
        }
        Separator {}
        FormatButton { iconName: "bold"; on: bar.s.bold === true; enabled: bar.markup; tip: "Bold (Ctrl+B)"; onClicked: bar.editor.format("bold") }
        FormatButton { iconName: "italic"; on: bar.s.italic === true; enabled: bar.markup; tip: "Italic (Ctrl+I)"; onClicked: bar.editor.format("italic") }
        FormatButton { iconName: "underline"; on: bar.s.underline === true; enabled: bar.markup; tip: "Underline (Ctrl+U)"; onClicked: bar.editor.format("underline") }
        FormatButton { iconName: "strikethrough"; on: bar.s.strike === true; enabled: bar.markup; tip: "Strikethrough (Ctrl+Shift+X)"; onClicked: bar.editor.format("strike") }
        Separator {}
        FormatButton { iconName: "code"; on: bar.s.code === true; enabled: bar.markup || bar.mode === "raw" && bar.s.code; tip: "Code (Ctrl+Shift+C)"; onClicked: bar.editor.format("code") }
        FormatButton { iconName: "highlight"; on: bar.s.highlight === true; enabled: bar.markup; tip: "Highlight"; onClicked: bar.editor.format("highlight") }
        FormatButton { iconName: "superscript"; on: bar.s.superscript === true; enabled: bar.markup; tip: "Superscript"; onClicked: bar.editor.format("superscript") }
        FormatButton { iconName: "subscript"; on: bar.s.subscript === true; enabled: bar.markup; tip: "Subscript"; onClicked: bar.editor.format("subscript") }
        Separator {}
        FormatButton { iconName: "list"; on: bar.s.list === 1; enabled: bar.markup; tip: "Bullet list (Ctrl+Shift+8)"; onClicked: bar.editor.format("bullet") }
        FormatButton { iconName: "listNumbers"; on: bar.s.list === 2; enabled: bar.markup; tip: "Numbered list (Ctrl+Shift+7)"; onClicked: bar.editor.format("numbered") }
        FormatButton { iconName: "blockquote"; on: bar.s.quote === true; enabled: bar.markup; tip: "Quote"; onClicked: bar.editor.format("quote") }
        Separator {}
        FormatButton { iconName: "math"; on: bar.s.math === true; enabled: bar.markup || bar.s.math === true; tip: "Math (Ctrl+M)"; onClicked: bar.editor.format("math") }
        FormatButton { iconName: "mathFunction"; on: bar.s.displayMath === true; enabled: bar.markup || bar.s.displayMath === true; tip: "Display math (Ctrl+Shift+M)"; onClicked: bar.editor.format("displayMath") }
        Separator {}
        FormatButton { iconName: "link"; on: bar.s.link === true; enabled: bar.markup; tip: "Link (Ctrl+Shift+K)"; onClicked: bar.editor.format("link") }
        FormatButton { iconName: "notes"; on: bar.s.footnote === true; enabled: bar.markup; tip: "Footnote (Ctrl+Alt+F)"; onClicked: bar.editor.format("footnote") }
        FormatButton { iconName: "at"; enabled: bar.markup; tip: "Reference to a label (@)"; onClicked: bar.editor.insertReference() }
        FormatButton { iconName: "photo"; enabled: bar.markup; tip: "Figure with an image…"; onClicked: bar.figureRequested() }
        FormatButton { iconName: "table"; enabled: bar.markup; tip: "Table"; onClicked: bar.editor.insertTable() }
    }

    PMenu {
        id: styleMenu
        PMenuItem { text: "Body text"; radio: true; checked: bar.paragraphStyle === "Body text"; shortcutText: "Ctrl+Alt+0"; onTriggered: bar.editor.format("paragraph") }
        PMenuItem { text: "Heading 1"; radio: true; checked: bar.s.heading === 1; shortcutText: "Ctrl+Alt+1"; font.pixelSize: Theme.body + 4; font.weight: Font.DemiBold; onTriggered: bar.editor.format("heading1") }
        PMenuItem { text: "Heading 2"; radio: true; checked: bar.s.heading === 2; shortcutText: "Ctrl+Alt+2"; font.pixelSize: Theme.body + 2; font.weight: Font.DemiBold; onTriggered: bar.editor.format("heading2") }
        PMenuItem { text: "Heading 3"; radio: true; checked: bar.s.heading === 3; shortcutText: "Ctrl+Alt+3"; font.weight: Font.DemiBold; onTriggered: bar.editor.format("heading3") }
        PMenuSeparator {}
        PMenuItem { text: "Bullet list"; radio: true; checked: bar.s.list === 1; shortcutText: "Ctrl+Shift+8"; onTriggered: bar.editor.format("bullet") }
        PMenuItem { text: "Numbered list"; radio: true; checked: bar.s.list === 2; shortcutText: "Ctrl+Shift+7"; onTriggered: bar.editor.format("numbered") }
        PMenuItem { text: "Quote"; radio: true; checked: bar.s.quote === true; onTriggered: bar.editor.format("quote") }
        onClosed: bar.editor.forceEditorFocus()
    }

    Hairline { anchors.bottom: parent.bottom; width: parent.width }
}
