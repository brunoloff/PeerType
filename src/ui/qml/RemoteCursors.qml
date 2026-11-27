import QtQuick
import PeerType

// Other people's cursors and selections in this file, in their colour, with their names.
Item {
    id: cursorLayer
    required property TextEdit editor
    required property string path

    Repeater {
        model: Workspace.session.cursors
        delegate: Item {
            id: person
            required property var modelData
            readonly property color color: Theme.personColor(modelData.color)
            readonly property int length: cursorLayer.editor.length
            readonly property int position: Math.min(modelData.position, length)
            readonly property int anchor: Math.min(modelData.anchor, length)
            readonly property rect place: cursorLayer.editor.positionToRectangle(position)
            // The selection's ends, first to last; a selection over several lines is drawn as
            // the rest of its first line, the lines between, and the start of its last line.
            readonly property rect from: cursorLayer.editor.positionToRectangle(Math.min(position, anchor))
            readonly property rect to: cursorLayer.editor.positionToRectangle(Math.max(position, anchor))
            readonly property bool oneLine: from.y === to.y
            readonly property real rightEdge: cursorLayer.width - cursorLayer.editor.rightPadding
            readonly property real leftEdge: cursorLayer.editor.leftPadding
            visible: modelData.path === cursorLayer.path
            anchors.fill: parent
            z: 5

            Rectangle {
                visible: person.position !== person.anchor
                color: person.color
                opacity: 0.22
                x: person.from.x
                y: person.from.y
                width: (person.oneLine ? person.to.x : person.rightEdge) - person.from.x
                height: person.from.height
            }
            Rectangle {
                visible: person.position !== person.anchor && !person.oneLine
                color: person.color
                opacity: 0.22
                x: person.leftEdge
                y: person.from.y + person.from.height
                width: person.rightEdge - person.leftEdge
                height: person.to.y - y
            }
            Rectangle {
                visible: person.position !== person.anchor && !person.oneLine
                color: person.color
                opacity: 0.22
                x: person.leftEdge
                y: person.to.y
                width: person.to.x - person.leftEdge
                height: person.to.height
            }

            Rectangle {
                x: person.place.x
                y: person.place.y
                width: 2
                height: person.place.height
                color: person.color
            }
            Rectangle {
                visible: Workspace.settings.cursorNames
                x: person.place.x - 1
                y: person.place.y - height + 1
                width: name.implicitWidth + 8
                height: name.implicitHeight + 2
                radius: 3
                color: person.color
                UiText {
                    id: name
                    anchors.centerIn: parent
                    text: person.modelData.name
                    color: "white"
                    font.pixelSize: Theme.caption
                }
            }
        }
    }
}
