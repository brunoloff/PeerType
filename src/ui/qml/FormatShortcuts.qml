import QtQuick
import PeerType

// The formatting shortcuts, as word processors have them (the toolbar shows the same).
Item {
    id: shortcuts
    required property var editor // EditorPane
    property bool active: false

    component FormatShortcut: Shortcut {
        property string command
        context: Qt.ApplicationShortcut // the pages' own window too
        enabled: shortcuts.active
        onActivated: shortcuts.editor.format(command)
    }
    FormatShortcut { sequences: [StandardKey.Bold]; command: "bold" }
    FormatShortcut { sequences: [StandardKey.Italic]; command: "italic" }
    FormatShortcut { sequences: [StandardKey.Underline]; command: "underline" }
    FormatShortcut { sequence: "Ctrl+Shift+X"; command: "strike" }
    FormatShortcut { sequence: "Ctrl+Shift+C"; command: "code" }
    FormatShortcut { sequence: "Ctrl+M"; command: "math" }
    FormatShortcut { sequence: "Ctrl+Shift+M"; command: "displayMath" }
    FormatShortcut { sequence: "Ctrl+Shift+K"; command: "link" }
    FormatShortcut { sequence: "Ctrl+Alt+F"; command: "footnote" }
    FormatShortcut { sequences: ["Ctrl+Shift+8", "Ctrl+*"]; command: "bullet" }
    FormatShortcut { sequences: ["Ctrl+Shift+7", "Ctrl+&"]; command: "numbered" }
    FormatShortcut { sequence: "Ctrl+Alt+0"; command: "paragraph" }
    FormatShortcut { sequence: "Ctrl+Alt+1"; command: "heading1" }
    FormatShortcut { sequence: "Ctrl+Alt+2"; command: "heading2" }
    FormatShortcut { sequence: "Ctrl+Alt+3"; command: "heading3" }
}
