import QtQuick
import QtQuick.Templates as T
import PeerType

// A slider: a hairline track, ink up to the handle.
T.Slider {
    id: slider
    implicitWidth: 160
    implicitHeight: 22
    focusPolicy: Qt.TabFocus
    background: Rectangle {
        x: slider.leftPadding
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: slider.availableWidth
        height: 3
        radius: 2
        color: Theme.border
        Rectangle { width: slider.visualPosition * parent.width; height: parent.height; radius: 2; color: Theme.ink }
    }
    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: 14
        height: 14
        radius: 7
        color: Theme.surface
        border.width: 1
        border.color: slider.pressed ? Theme.ink : Theme.borderStrong
    }
}
