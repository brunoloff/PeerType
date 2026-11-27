import QtQuick
import PeerType

// A one-pixel divider; horizontal unless vertical is set.
Rectangle {
    property bool vertical: false
    implicitWidth: vertical ? 1 : 10
    implicitHeight: vertical ? 10 : 1
    color: Theme.border
}
