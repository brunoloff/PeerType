import QtQuick
import PeerType

// A person's initial on their colour.
Rectangle {
    property string name
    property int person: 0
    property int size: 22
    property bool ringed: false
    width: size
    height: size
    radius: size / 2
    color: Theme.personFillOf(person)
    border.width: ringed ? 1.5 : 0
    border.color: Theme.surface
    Text {
        anchors.centerIn: parent
        text: name.length > 0 ? name.charAt(0).toUpperCase() : "?"
        color: Theme.personInkOf(person)
        font.family: Theme.sansFont
        font.pixelSize: Math.round(size * 0.48)
        font.weight: Font.Medium
    }
}
