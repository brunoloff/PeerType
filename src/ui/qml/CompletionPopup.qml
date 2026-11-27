import QtQuick
import QtQuick.Templates as T
import PeerType

// Typst's completions at the cursor: the label in mono and a short description.
T.Popup {
    id: popup
    property int from: 0
    property var items: []
    property int askedAt: -1 // the cursor position the completions were asked for
    signal applied(int from, string apply)
    width: 380
    height: Math.min(view.contentHeight + 10, 264)
    padding: 5
    focus: false
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    background: Rectangle { color: Theme.surface; radius: Theme.menuRadius; border.width: 1; border.color: Theme.borderStrong }

    // The completions for what is typed already (the text from where they apply to the cursor):
    // those starting with it, then those containing it, case aside; all of them for nothing typed.
    function matching(all, typed) {
        const t = typed.toLowerCase()
        if (t === "")
            return all
        const starts = all.filter(i => i.label.toLowerCase().startsWith(t))
        return starts.concat(all.filter(i => !i.label.toLowerCase().startsWith(t) && i.label.toLowerCase().includes(t)))
    }
    function move(step) { view.currentIndex = Math.max(0, Math.min(view.count - 1, view.currentIndex + step)) }
    function apply() {
        const item = items[view.currentIndex]
        close()
        if (item)
            applied(from, item.apply || item.label)
    }
    onOpened: view.currentIndex = 0

    contentItem: ListView {
        id: view
        clip: true
        model: popup.items
        highlightMoveDuration: 0
        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            width: ListView.view.width
            height: 28
            radius: Theme.rowRadius
            color: ListView.isCurrentItem ? Theme.neutral : "transparent"
            UiText { id: label; x: 8; anchors.verticalCenter: parent.verticalCenter; text: row.modelData.label; font.family: Theme.monoFont; font.pixelSize: Theme.small }
            UiText {
                anchors.left: label.right
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.detail
                color: Theme.faint
                font.pixelSize: Theme.small
            }
            TapHandler { onTapped: { view.currentIndex = row.index; popup.apply() } }
        }
    }
}
