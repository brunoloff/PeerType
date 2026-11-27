import QtQuick
import PeerType

// One marker of a call that draws nothing, on its page: what it is, darker while the cursor
// is in it.
Rectangle {
    id: marker
    required property var place // {page, x, y, start, name}
    required property real pageScale
    property bool current: false
    x: place.x * pageScale
    y: place.y * pageScale
    width: label.implicitWidth + 8
    height: 13
    radius: 3
    color: current ? Theme.accentBg : Theme.neutral
    border.width: 1
    border.color: current ? Theme.accent : Theme.borderStrong
    opacity: 0.9
    UiText {
        id: label
        anchors.centerIn: parent
        text: ({ v: "↕ v", h: "↔ h", pagebreak: "⤓ page", colbreak: "⤓ col" })[marker.place.name] || marker.place.name
        font.pixelSize: 9
        color: marker.current ? Theme.accentText : Theme.muted
    }
}
