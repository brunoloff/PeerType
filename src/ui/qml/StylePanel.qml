pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType

// The document's style: the set rules of the file being edited (#set text(...), #set
// heading(...)), each with the call inspector's property editors, and new rules added after
// the last one (or at the top of the file).
Item {
    id: panel
    required property var editor // EditorPane
    property var rules: []
    readonly property var kinds: ["text", "par", "page", "heading", "figure", "table", "list", "enum",
                                  "block", "math.equation", "link", "footnote.entry", "outline", "bibliography"]

    // For the property editors: the source and edits to it.
    function textOf(range) { return editor.textRange(range.start, range.end) }
    function applyEdit(edit) {
        editor.replaceRange(edit.from, edit.to, edit.text)
        refresh()
    }
    function done() {}
    function refresh() { rules = visible ? editor.source.setRules() : [] }

    // A new rule goes after the last one, else after the imports at the top.
    function addRule(name) {
        let at = 0
        if (rules.length > 0)
            at = rules[rules.length - 1].range.end
        else {
            const head = editor.textRange(0, 4000)
            const imports = /^(?:\s*#import[^\n]*\n)*/.exec(head)[0]
            at = imports.length
        }
        const before = at > 0 && editor.textRange(at - 1, at) !== "\n" ? "\n" : ""
        editor.replaceRange(at, at, before + "#set " + name + "()" + (at === 0 ? "\n" : ""))
        refresh()
    }

    onVisibleChanged: refresh()
    Connections {
        target: panel.editor
        function onContentChanged() { if (panel.visible) refreshTimer.restart() }
        function onPathChanged() { panel.refresh() }
    }
    Timer { id: refreshTimer; interval: 250; onTriggered: panel.refresh() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8
        UiText { text: "Document style"; font.weight: Font.Medium }
        UiText {
            Layout.fillWidth: true
            text: panel.rules.length === 0 ? "No set rules in " + panel.editor.path + " yet." : "Set rules in " + panel.editor.path
            color: Theme.muted
            font.pixelSize: Theme.small
            wrapMode: Text.Wrap
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ColumnLayout {
                width: parent.width
                spacing: 8
                Repeater {
                    model: panel.rules
                    delegate: Rectangle {
                        id: ruleCard
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: sheet.implicitHeight + 16
                        radius: Theme.radius
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border
                        CallInspector {
                            id: sheet
                            x: 8
                            y: 8
                            width: parent.width - 16
                            host: panel
                            call: ruleCard.modelData
                            expanded: true
                            foldable: false
                        }
                        TapHandler {
                            acceptedButtons: Qt.LeftButton
                            onDoubleTapped: panel.editor.setCursor(ruleCard.modelData.range.start)
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Icon { name: "plus"; size: 13; color: Theme.faint }
            PComboBox {
                Layout.fillWidth: true
                displayText: "Add a rule for…"
                model: panel.kinds
                onActivated: index => panel.addRule(panel.kinds[index])
            }
        }
    }
}
