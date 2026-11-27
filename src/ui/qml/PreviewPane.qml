import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType

// The compiled pages on the desk, redrawn only where they changed, with the editors' cursors and
// selections. Clicking puts the cursor there and makes the pages the active side (Ctrl+click:
// the source), dragging selects. While the pages are active and the cursor is in an equation,
// the source lens opens under it. While the history previews a commit, a banner says so.
Rectangle {
    id: preview
    color: Theme.desk
    property real zoom: 1.0
    // Ctrl+plus, Ctrl+minus and Ctrl+wheel with the pages active, and the buttons under them.
    function zoomBy(steps) { zoom = Math.max(0.25, Math.min(4, zoom * Math.pow(1.1, steps))) }
    readonly property real fitWidth: Math.max(100, pages.width - 48)
    readonly property var myCarets: Workspace.carets.carets.filter(c => c.mine)

    required property var editor // EditorPane, for the source lens
    property string side: "source" // where the cursor is active
    property bool nameShown: false // my name by my cursor, for a moment after a switch

    signal pulseCursor()
    signal sideRequested(string side)
    signal toggleSideRequested()
    // A selection made on the pages, for the editor.
    signal selectInSource(string path, int anchor, int position)
    // A double or triple click on the pages: the word or line at a source position.
    signal selectUnitInSource(string path, int position, string unit)

    // Ctrl+Enter: scrolls to my cursor on the pages, unless it is in view already (the place
    // nearest the page in view, for text shown more than once), and rings it.
    function revealCursor() {
        if (myCarets.length === 0)
            return
        const target = nearestCaret(myCarets)
        if (!inView(target, 8))
            scrollTo(target, "third")
        Qt.callLater(preview.pulseCursor)
    }
    // A place in a file (a heading chosen in the outline, a search result) brought into view.
    function showPlace(path, position) {
        const caret = Workspace.carets.caretAt(path, position)
        if (caret.page !== undefined)
            scrollTo(caret, "third")
    }
    // Of carets for the same place, the one on the page nearest the page in view.
    function nearestCaret(carets) {
        const shown = Math.max(0, pages.indexAt(pages.width / 2, pages.contentY + pages.height / 2))
        let target = carets[0]
        for (const c of carets)
            if (Math.abs(c.page - shown) < Math.abs(target.page - shown))
                target = c
        return target
    }
    // Whether a caret is in view, at least margin pixels from the edges.
    function inView(caret, margin) {
        const item = pages.itemAtIndex(caret.page)
        if (!item)
            return false
        const top = item.y + caret.top * item.pageScale // qmllint disable missing-property
        const bottom = top + caret.height * item.pageScale // qmllint disable missing-property
        return top >= pages.contentY + margin && bottom <= pages.contentY + pages.height - margin
    }
    // Scrolls a caret into view: a third of the way down ("third"), or just inside the edge it
    // went past ("edge", as the cursor moves along the pages).
    function scrollTo(caret, how) {
        let item = pages.itemAtIndex(caret.page)
        if (!item) {
            pages.positionViewAtIndex(caret.page, ListView.Beginning)
            item = pages.itemAtIndex(caret.page)
        }
        if (!item)
            return
        const margin = 32
        const top = item.y + caret.top * item.pageScale // qmllint disable missing-property
        const bottom = top + caret.height * item.pageScale // qmllint disable missing-property
        let wanted = top - pages.height / 3
        if (how === "edge") {
            if (top < pages.contentY + margin)
                wanted = top - margin
            else if (bottom > pages.contentY + pages.height - margin)
                wanted = bottom - pages.height + margin
            else
                return
        }
        const lowest = pages.originY - pages.topMargin
        const highest = pages.originY + pages.contentHeight + pages.bottomMargin - pages.height
        pages.contentY = Math.max(lowest, Math.min(wanted, Math.max(lowest, highest)))
    }
    // PgUp and PgDown on the pages: the view a screen up or down, and the cursor with it to the
    // text at the same place in the view.
    function screenStep(direction, select) {
        if (myCarets.length === 0)
            return
        const c = nearestCaret(myCarets)
        const item = pages.itemAtIndex(c.page)
        if (!item)
            return
        const step = pages.height * 0.85
        const y = item.y + (c.top + c.height / 2) * item.pageScale + direction * step // qmllint disable missing-property
        const x = item.x + item.sheetItem.x + c.x * item.pageScale // qmllint disable missing-property
        const index = pages.indexAt(x, y)
        const target = index >= 0 ? pages.itemAtIndex(index) : null
        const lowest = pages.originY - pages.topMargin
        const highest = pages.originY + pages.contentHeight + pages.bottomMargin - pages.height
        pages.contentY = Math.max(lowest, Math.min(pages.contentY + direction * step, Math.max(lowest, highest)))
        if (!target)
            return
        const s = target.pageScale // qmllint disable missing-property
        const found = Workspace.carets.positionAt(index, c.x, (y - target.y) / s)
        if (found.path === editor.path)
            editor.moveCursor(found.position, select)
    }
    // While the pages are the active side, they follow my cursor when it moves out of view
    // (by the keyboard, or as typing pushes it on), but not when only the pages changed.
    property string followedAt: ""
    function followCursor() {
        const mine = Workspace.carets.carets.filter(c => c.mine)
        if (side !== "page" || mine.length === 0)
            return
        const target = nearestCaret(mine)
        const at = target.page + ":" + target.top + ":" + target.x
        if (at === followedAt)
            return
        followedAt = at
        scrollTo(target, "edge")
    }
    Connections {
        target: Workspace.carets
        function onCaretsChanged() { preview.followCursor() }
    }

    // For the app's tests (tests/app).
    readonly property alias pageList: pages
    readonly property alias pageMouseArea: pageMouse
    readonly property alias mathLens: lens
    readonly property alias linkCard: linkLens
    readonly property alias pageCards: cards
    readonly property alias pageMenu: pageMenu

    // Moving the cursor while the pages are active (Left, Right, Up, Down, Home, End).
    readonly property PageMotion motion: PageMotion {
        editor: preview.editor
        onCrossFile: (path, position) => preview.selectInSource(path, position, position)
    }

    PageLens {
        id: lens
        list: pages
        editor: preview.editor
        active: preview.side === "page"
        onToggleSide: preview.toggleSideRequested()
        onVerticalLeave: (direction, select) => preview.motion.vertical(direction, select)
    }
    LinkLens {
        id: linkLens
        list: pages
        editor: preview.editor
        active: preview.side === "page"
        suspended: lens.isOpen
    }
    // The other cards at the cursor (calls, tables, references, figures, ...), and the markers
    // of calls that draw nothing.
    SpacerMarkers {
        id: markers
        editor: preview.editor
        active: preview.side === "page" && Workspace.previewing === ""
    }
    PageCards {
        id: cards
        list: pages
        editor: preview.editor
        active: preview.side === "page"
        suspended: lens.isOpen || linkLens.isOpen
        markers: markers
        onToggleSide: preview.toggleSideRequested()
    }

    Rectangle {
        id: pastBanner
        visible: Workspace.previewing !== ""
        anchors.top: parent.top
        width: parent.width
        height: visible ? 34 : 0
        color: Theme.accentBg
        z: 2
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            Icon { name: "history"; size: 15; color: Theme.accentText }
            UiText { text: "Showing " + Workspace.previewing.substring(0, 7); color: Theme.accentText; font.pixelSize: Theme.small; Layout.fillWidth: true }
            PButton { text: "Back to now"; variant: "ghost"; textColor: Theme.accentText; implicitHeight: 24; onClicked: Workspace.exitPreview() }
        }
    }

    ListView {
        id: pages
        anchors.fill: parent
        anchors.topMargin: pastBanner.height
        anchors.bottomMargin: 40
        clip: true
        spacing: 16
        topMargin: 16
        bottomMargin: 16
        model: Workspace.pages
        cacheBuffer: 2000
        ScrollBar.vertical: ScrollBar {}

        // Which pages are on screen, so that they are drawn before those kept around them.
        function pageAt(y, step) {
            for (let i = 0; i < 2; ++i) {
                const index = indexAt(width / 2, y + i * step)
                if (index >= 0)
                    return index
            }
            return -1
        }
        function reportShown() {
            if (count === 0)
                return
            const first = pageAt(contentY, spacing + 1)
            const last = pageAt(contentY + height - 1, -(spacing + 1))
            Workspace.showingPages(first < 0 ? 0 : first, last < 0 ? count - 1 : last)
        }
        onContentYChanged: reportShown()
        onHeightChanged: reportShown()
        onCountChanged: reportShown()

        delegate: Item {
            id: page
            required property int index
            required property real widthPt
            required property real heightPt
            required property string pageKey
            readonly property real pageScale: preview.fitWidth * preview.zoom / widthPt
            property alias sheetItem: sheet
            // The space opened under display math for the source lens.
            readonly property real cutPx: lens.cutPt * pageScale + 4
            property real gap: lens.gapPage === index ? lens.gap : 0
            Behavior on gap { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            width: pages.width
            height: heightPt * pageScale + gap
            // A point given in from's coordinates, in points on this page (the gap taken out).
            function pagePoint(from, mx, my) {
                const p = sheet.mapFromItem(from, mx, my)
                const y = gap > 0 && p.y > cutPx ? Math.max(cutPx, p.y - gap) : p.y
                return Qt.point(p.x / pageScale, y / pageScale)
            }

            Rectangle {
                id: sheet
                anchors.horizontalCenter: parent.horizontalCenter
                width: page.widthPt * page.pageScale
                height: parent.height
                color: "white"
                border.width: 1
                border.color: Theme.border
                PageImage {
                    id: picture
                    x: 1
                    y: 1
                    width: sheet.width - 2
                    height: page.heightPt * page.pageScale - 2
                    // The key changes only when the page does, so others are not redrawn.
                    source: "image://pages/" + page.pageKey + "/" + page.index
                    readonly property int wantedWidth: Math.round(width * Screen.devicePixelRatio)
                    // While the pane is being resized or zoomed, the picture is stretched;
                    // it is drawn again at the new size once the size settles.
                    onWantedWidthChanged: pixelWidth > 0 ? settle.restart() : pixelWidth = wantedWidth
                    Component.onCompleted: pixelWidth = wantedWidth
                    Timer {
                        id: settle
                        interval: 150
                        onTriggered: picture.pixelWidth = picture.wantedWidth
                    }
                }
                // With a gap open, the page is drawn in two parts around it.
                ShaderEffectSource {
                    visible: page.gap > 0
                    hideSource: page.gap > 0
                    sourceItem: picture
                    x: 1
                    y: 1
                    width: picture.width
                    height: Math.max(1, page.cutPx - 1)
                    sourceRect: Qt.rect(0, 0, picture.width, height)
                }
                ShaderEffectSource {
                    visible: page.gap > 0
                    sourceItem: picture
                    x: 1
                    y: page.cutPx + page.gap
                    width: picture.width
                    height: Math.max(1, picture.height - page.cutPx + 1)
                    sourceRect: Qt.rect(0, page.cutPx - 1, picture.width, height)
                }
                // An equation with an error shows faded, as its last good version.
                Repeater {
                    model: lens.fadedAreas
                    delegate: Rectangle {
                        required property var modelData
                        visible: modelData.page === page.index
                        x: modelData.x * page.pageScale - 2
                        y: modelData.y * page.pageScale - 2
                        width: modelData.width * page.pageScale + 4
                        height: modelData.height * page.pageScale + 4
                        color: "white"
                        opacity: 0.55
                    }
                }
                Repeater {
                    model: markers.places.filter(p => p.page === page.index)
                    delegate: SpacerMarker {
                        required property var modelData
                        place: modelData
                        pageScale: page.pageScale
                        current: cards.isOpen && cards.call !== null && cards.call.range.start === modelData.start
                    }
                }
                PageCursors {
                    id: carets
                    anchors.fill: parent
                    pageIndex: page.index
                    pageScale: page.pageScale
                    showMyName: preview.nameShown
                    pageActive: preview.side === "page"
                    hideMine: lens.isOpen && lens.stale
                    cutPx: page.cutPx
                    gap: page.gap
                    visible: Workspace.previewing === ""
                    Connections { target: preview; function onPulseCursor() { carets.pulse() } }
                }
            }
        }
    }

    EditContextMenu { id: pageMenu; editor: preview.editor }

    PageMouse {
        id: pageMouse
        anchors.fill: pages
        anchors.rightMargin: 12 // the scroll bar
        list: pages
        enabled: Workspace.previewing === ""
        lens: lens.isOpen ? lens.lensItem : linkLens.isOpen ? linkLens.cardItem : cards.isOpen ? cards.cardItem : null
        editor: preview.editor
        onPressedOnPage: preview.editor.forceEditorFocus()
        // The right button on the pages: outside the selection, the cursor goes there first.
        onContextRequested: (found, x, y) => {
            const editor = preview.editor
            const inside = found && found.path === editor.path && editor.hasSelection
                           && found.position >= editor.selectionStart && found.position <= editor.selectionEnd
            if (found && found.path === editor.path && !inside)
                editor.setCursor(found.position)
            preview.sideRequested("page")
            pageMenu.popup(pageMouse, x, y)
        }
        onClickedAt: (page, x, y, control) => {
            // A marker of a call that draws nothing: the cursor goes into the call.
            const marker = markers.hit(page, x, y)
            if (marker && !control)
                preview.editor.setCursor(marker.start + 1)
            else
                Workspace.jumpFromClick(page, x, y)
            preview.sideRequested(control ? "source" : "page")
        }
        onZoomed: steps => preview.zoomBy(steps)
        onUnitClicked: (path, position, unit) => {
            preview.selectUnitInSource(path, position, unit)
            preview.sideRequested("page")
        }
        onSelected: (path, anchor, position) => {
            preview.selectInSource(path, anchor, position)
            preview.sideRequested("page")
        }
    }

    NoPages {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 420)
        visible: pages.count === 0 && Workspace.isOpen
    }

    ZoomBar {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 6
        preview: preview
    }
}
