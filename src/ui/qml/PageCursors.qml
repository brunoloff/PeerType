pragma ComponentBehavior: Bound
import QtQuick
import PeerType

// The editors' selections and cursors on one page: mine and those of the people in the session,
// each in its person's colour, with their names when the settings say so (mine while
// showMyName). A cursor whose place shows nothing (code) stands faded at the nearest text.
// pulse() rings my cursor once. My cursor blinks while the pages are the active side. Below
// cutPx, everything moves down by gap (the space opened for the source lens).
Item {
    id: cursors
    required property int pageIndex
    required property real pageScale
    property bool showMyName: false
    property bool pageActive: false
    property bool hideMine: false // my place on these pages is out of date
    property real cutPx: 0
    property real gap: 0
    function shifted(y) { return gap > 0 && y >= cutPx ? y + gap : y }

    signal pulse()

    // This page's own selections and carets. A model is replaced only when its page's entries
    // change, so that typing on one page does not rebuild the cursors of every other page. The
    // entries are compared as text and copied: the lists read from Workspace.carets refer to
    // its current value, so a kept one would always look up to date.
    property var pageSelections: []
    property var pageCarets: []
    property string selectionsText: "[]"
    property string caretsText: "[]"
    function update() {
        const on = Workspace.settings.cursorsInPages
        const selections = JSON.stringify(on ? Workspace.carets.selections.filter(a => a.page === pageIndex) : [])
        const carets = JSON.stringify(on ? Workspace.carets.carets.filter(c => c.page === pageIndex) : [])
        if (selections !== selectionsText) {
            selectionsText = selections
            pageSelections = JSON.parse(selections)
        }
        if (carets !== caretsText) {
            caretsText = carets
            pageCarets = JSON.parse(carets)
        }
    }
    onPageIndexChanged: update()
    Component.onCompleted: update()
    Connections { target: Workspace.carets; function onCaretsChanged() { cursors.update() } }
    Connections { target: Workspace.settings; function onCursorsInPagesChanged() { cursors.update() } }

    Repeater {
        model: cursors.pageSelections
        // Edges on whole pixels, so that a selection's areas meet without a seam.
        delegate: Rectangle {
            required property var modelData
            readonly property real s: cursors.pageScale
            x: Math.round(modelData.x * s)
            readonly property real topPx: Math.round(modelData.y * s)
            readonly property real bottomPx: Math.round((modelData.y + modelData.height) * s)
            y: cursors.shifted(topPx)
            width: Math.round((modelData.x + modelData.width) * s) - x
            height: (cursors.gap > 0 && topPx < cursors.cutPx && bottomPx > cursors.cutPx ? bottomPx + cursors.gap : cursors.shifted(bottomPx)) - y
            color: Theme.personColor(modelData.color)
            opacity: modelData.mine ? 0.2 : 0.16
        }
    }

    Repeater {
        model: cursors.pageCarets
        delegate: Item {
            id: caret
            required property var modelData
            readonly property color color: Theme.personColor(modelData.color)
            visible: !(modelData.mine && cursors.hideMine)
            x: modelData.x * cursors.pageScale
            y: cursors.shifted(modelData.top * cursors.pageScale)
            width: 1
            height: Math.max(4, modelData.height * cursors.pageScale)
            Rectangle {
                id: bar
                // Faded while the place shows nothing, and mine while the source is active.
                opacity: (caret.modelData.exact ? 1 : 0.45) * (caret.modelData.mine && !cursors.pageActive ? 0.55 : 1)
                x: -width / 2
                width: Math.max(1.5, Math.min(2.5, 1.2 * cursors.pageScale))
                height: parent.height
                radius: width / 2
                color: caret.color
                SequentialAnimation on visible {
                    id: blink
                    running: caret.modelData.mine && cursors.pageActive
                    loops: Animation.Infinite
                    PropertyAction { value: true }
                    PauseAnimation { duration: 530 }
                    PropertyAction { value: false }
                    PauseAnimation { duration: 530 }
                    onRunningChanged: if (!running) bar.visible = true
                }
            }
            // The bar shows at once where the cursor lands, then blinks.
            onXChanged: if (blink.running) blink.restart()
            onYChanged: if (blink.running) blink.restart()
            Rectangle {
                visible: caret.modelData.mine ? cursors.showMyName : Workspace.settings.cursorNames
                x: -1
                y: -height
                width: name.implicitWidth + 8
                height: name.implicitHeight + 2
                radius: 3
                color: caret.color
                UiText {
                    id: name
                    anchors.centerIn: parent
                    text: caret.modelData.name
                    color: "white"
                    font.pixelSize: Theme.caption
                }
            }
            // The ring that shows where my cursor is after Ctrl+Enter.
            Rectangle {
                id: ring
                anchors.centerIn: parent
                width: caret.height * 1.6
                height: width
                radius: width / 2
                color: "transparent"
                border.width: 2
                border.color: caret.color
                opacity: 0
                ParallelAnimation {
                    id: ringing
                    NumberAnimation { target: ring; property: "opacity"; from: 0.9; to: 0; duration: 700; easing.type: Easing.OutCubic }
                    NumberAnimation { target: ring; property: "scale"; from: 0.4; to: 1.6; duration: 700; easing.type: Easing.OutCubic }
                }
            }
            Connections {
                target: cursors
                enabled: caret.modelData.mine && caret.visible
                function onPulse() { ringing.restart() }
            }
        }
    }
}
