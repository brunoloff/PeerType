import QtQuick
import PeerType

// A card on the pages, under a place on them with a notch pointing at it: the frame the
// preview's cards (link, call inspector, table strip, references, ...) share. It lives in the
// pages' list content so that it scrolls with them, and is shown while open on a page that is
// laid out. What goes in it is its content, laid out at contentWidth.
Item {
    id: frame
    required property ListView list
    property bool open: false
    property int page: -1
    property real notchPt: 0 // where the notch points: x on the page, in points
    property real topPt: 0   // the card's top: y on the page, in points (under the line)
    property real preferredWidth: 460
    property color borderColor: Theme.borderStrong
    default property alias content: inner.data
    readonly property real contentWidth: body.width - 20

    readonly property Item pageItem: open && page >= 0 ? list.itemAtIndex(page) : null
    readonly property real pageScale: pageItem ? pageItem.pageScale : 1 // qmllint disable missing-property
    readonly property real sheetX: pageItem ? pageItem.sheetItem.x : 0 // qmllint disable missing-property
    readonly property real sheetWidth: pageItem ? pageItem.sheetItem.width : 400 // qmllint disable missing-property
    readonly property real pageX: pageItem ? pageItem.x + sheetX : 0

    parent: list.contentItem
    z: 10
    visible: open && pageItem !== null
    width: Math.max(220, Math.min(sheetWidth - 16, list.width - 16, preferredWidth))
    height: body.y + body.height
    // Inside the page and inside the view (the page may be wider than it).
    readonly property real leftmost: Math.max(pageX, list.contentX) + 8
    readonly property real rightmost: Math.min(pageX + sheetWidth, list.contentX + list.width) - width - 8
    x: Math.max(leftmost, Math.min(rightmost, pageX + notchPt * pageScale - 28))
    y: (pageItem ? pageItem.y : 0) + 1 + topPt * pageScale + 4
    readonly property real notchX: pageX + notchPt * pageScale - x

    // The notch: a square turned on its corner, half of it showing above the card.
    Rectangle {
        x: Math.max(12, Math.min(frame.width - 22, frame.notchX - 5))
        y: 1
        width: 10
        height: 10
        rotation: 45
        color: Theme.surface
        border.width: 1
        border.color: frame.borderColor
    }
    Rectangle {
        id: body
        y: 6
        width: parent.width
        height: inner.childrenRect.height + 14
        radius: Theme.radius
        color: Theme.surface
        border.width: 1
        border.color: frame.borderColor
        Item {
            id: inner
            x: 10
            y: 7
            width: frame.contentWidth
        }
    }
}
