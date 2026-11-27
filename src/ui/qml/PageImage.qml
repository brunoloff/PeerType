pragma ComponentBehavior: Bound

import QtQuick

// A page's picture that never goes blank: a new version (the page changed, or it is drawn at a
// new size) loads behind the one shown and takes its place only once it is ready. Meanwhile the
// old picture is stretched to the page's current size.
Item {
    id: root
    // image://pages/<hash>/<index>
    property string source
    // The width to draw at, in device pixels.
    property int pixelWidth

    property Image front: first
    readonly property Image back: front === first ? second : first

    onSourceChanged: load()
    onPixelWidthChanged: load()
    Component.onCompleted: load()

    function load() {
        if (source === "" || pixelWidth <= 0)
            return
        if (front.source.toString() === source && front.sourceSize.width === pixelWidth
                && front.status === Image.Ready)
            return
        back.sourceSize.width = pixelWidth
        back.source = source
        if (back.status === Image.Ready)
            front = back
    }

    component Layer: Image {
        id: layer
        anchors.fill: parent
        asynchronous: true
        cache: false
        smooth: true
        mipmap: true
        visible: layer === root.front
        onStatusChanged: {
            // Only the newest request takes over; a failed one leaves the old picture.
            if (layer.status === Image.Ready && layer === root.back && layer.source.toString() === root.source)
                root.front = layer
        }
    }

    Layer { id: first }
    Layer { id: second }
}
