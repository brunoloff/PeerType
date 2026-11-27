import QtQuick
import QtQuick.Templates as T
import PeerType

// A dropdown or context menu: white, hairline border, rounded, rows with icons and shortcuts.
T.Menu {
    id: menu
    // As wide as the widest row (at least 240), measured again each time it opens: rows change
    // (a label or shortcut that depends on a setting) while it is closed.
    function widest() {
        let widest = 240 - leftPadding - rightPadding
        for (let i = 0; i < count; ++i)
            widest = Math.max(widest, itemAt(i).implicitWidth)
        return widest + leftPadding + rightPadding
    }
    implicitWidth: widest()
    onAboutToShow: width = widest()
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    padding: 5
    margins: 6
    delegate: PMenuItem {}
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 90 } }
    contentItem: ListView {
        implicitHeight: contentHeight
        model: menu.contentModel
        interactive: false
        clip: true
        currentIndex: menu.currentIndex
    }
    background: Rectangle {
        color: Theme.surface
        radius: Theme.menuRadius
        border.width: 1
        border.color: Theme.borderStrong
    }
}
