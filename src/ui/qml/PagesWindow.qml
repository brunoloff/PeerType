import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import PeerType

// The pages in a window of their own (the "separate windows" layout), under the same formatting
// toolbar as the source's window. The preview is placed in contentArea by the main window.
// Typing here goes to the source editor, as it does when the pages share the main window:
// keys nothing here takes are passed on to it. Closing this window goes back to the pages
// beside the source.
Window {
    id: pagesWindow
    required property var editor // EditorPane
    property bool showToolbar: true
    readonly property Item contentArea: area
    signal figureRequested()
    signal closed()

    title: "Pages — PeerType"
    width: 860
    height: 1000
    color: Theme.surface
    transientParent: null // a window of its own, not kept above the source's

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        FormatBar {
            Layout.fillWidth: true
            visible: pagesWindow.showToolbar
            editor: pagesWindow.editor
            onFigureRequested: pagesWindow.figureRequested()
        }
        FocusScope {
            id: area
            Layout.fillWidth: true
            Layout.fillHeight: true
            focus: true
            Keys.forwardTo: [pagesWindow.editor.textArea]
        }
    }
    // With nothing else here holding the keyboard (a card that closed), it comes back here, to
    // be passed on.
    onActiveFocusItemChanged: if (activeFocusItem === null || activeFocusItem === contentItem) area.forceActiveFocus()
    onClosing: pagesWindow.closed()
}
