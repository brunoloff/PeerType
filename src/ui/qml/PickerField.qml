pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PeerType

// A field that searches a list while typed in: matches show under it ({value, title, detail}),
// the first or a clicked one is picked (Enter), Esc leaves the field as it was.
ColumnLayout {
    id: picker
    property string current: ""   // the value shown while the field is not being edited
    property var options: []      // [{value, title, detail}]
    property string placeholder: ""
    readonly property bool searching: field.activeFocus
    readonly property var matches: {
        const q = field.text.trim().toLowerCase()
        const all = options.filter(o => q === "" || o.value.toLowerCase().includes(q)
                                        || o.title.toLowerCase().includes(q) || o.detail.toLowerCase().includes(q))
        return all.slice(0, 6)
    }
    signal picked(string value)
    signal cancelled()
    spacing: 2
    onCurrentChanged: if (!field.activeFocus) field.text = current

    function pick(value) {
        picked(value)
        field.text = value
    }

    PTextField {
        id: field
        Layout.fillWidth: true
        implicitHeight: 28
        mono: true
        text: picker.current
        placeholderText: picker.placeholder
        onActiveFocusChanged: if (activeFocus) selectAll()
        Keys.onReturnPressed: picker.pick(picker.matches.length > 0 && text !== picker.current ? picker.matches[0].value : text.trim())
        Keys.onEnterPressed: picker.pick(picker.matches.length > 0 && text !== picker.current ? picker.matches[0].value : text.trim())
        Keys.onEscapePressed: { text = picker.current; picker.cancelled() }
    }
    Repeater {
        model: picker.searching ? picker.matches : []
        delegate: Rectangle {
            id: option
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: 26
            radius: Theme.rowRadius
            color: hover.hovered ? Theme.hover : "transparent"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                spacing: 8
                UiText { text: option.modelData.value; font.family: Theme.monoFont; font.pixelSize: Theme.small }
                UiText { Layout.fillWidth: true; text: option.modelData.title; color: Theme.muted; font.pixelSize: Theme.small }
                UiText { text: option.modelData.detail; color: Theme.faint; font.pixelSize: Theme.caption }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            // On press, before the field loses the keyboard and the list goes.
            TapHandler { gesturePolicy: TapHandler.DragThreshold; onPressedChanged: if (pressed) picker.pick(option.modelData.value) }
        }
    }
    UiText {
        visible: picker.searching && picker.matches.length === 0
        text: "Nothing matches."
        color: Theme.faint
        font.pixelSize: Theme.small
    }
}
