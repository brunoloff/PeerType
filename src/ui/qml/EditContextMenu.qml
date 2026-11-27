import QtQuick
import PeerType

// The right button's menu, on the source and on the pages alike: it edits the source.
PMenu {
    id: menu
    required property var editor // EditorPane

    PMenuItem { text: "Cut"; iconName: "cut"; shortcutText: "Ctrl+X"; enabled: menu.editor.hasSelection; onTriggered: menu.editor.cut() }
    PMenuItem { text: "Copy"; iconName: "copy"; shortcutText: "Ctrl+C"; enabled: menu.editor.hasSelection; onTriggered: menu.editor.copy() }
    PMenuItem { text: "Paste"; iconName: "clipboard"; shortcutText: "Ctrl+V"; enabled: menu.editor.canPaste; onTriggered: menu.editor.paste() }
    PMenuSeparator {}
    PMenuItem { text: "Select all"; iconName: "fileText"; shortcutText: "Ctrl+A"; onTriggered: menu.editor.selectAll() }

    // The keyboard goes back to the editor, as before the menu opened.
    onClosed: editor.forceEditorFocus()
}
