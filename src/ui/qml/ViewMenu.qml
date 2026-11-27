import QtQuick
import PeerType

PMenu {
    id: menu
    signal action(string name)
    property bool sidebarOpen: true
    PMenuItem { text: "Files"; iconName: "files"; onTriggered: menu.action("files") }
    PMenuItem { text: "Outline"; iconName: "listTree"; onTriggered: menu.action("outline") }
    PMenuItem { text: "Search"; iconName: "search"; shortcutText: "Ctrl+F"; onTriggered: menu.action("search") }
    PMenuItem { text: "History"; iconName: "history"; shortcutText: "Ctrl+Shift+H"; onTriggered: menu.action("history") }
    PMenuItem { text: menu.sidebarOpen ? "Hide side panel" : "Show side panel"; iconName: "menu2"; onTriggered: menu.action("sidebar") }
    PMenuSeparator {}
    // The layout: one choice of three. Ctrl+\ goes on to the next, so it is shown by that one.
    readonly property string layout: Workspace.settings.pagesWindow ? "windows" : Workspace.settings.oneSide ? "one" : "split"
    PMenuItem {
        text: "Source and pages side by side"
        radio: true
        checked: !Workspace.settings.oneSide && !Workspace.settings.pagesWindow
        shortcutText: menu.layout === "windows" ? "Ctrl+\\" : ""
        onTriggered: menu.action("layout-split")
    }
    PMenuItem {
        text: "One side at a time"
        radio: true
        checked: Workspace.settings.oneSide && !Workspace.settings.pagesWindow
        shortcutText: menu.layout === "split" ? "Ctrl+\\" : ""
        onTriggered: menu.action("layout-one")
    }
    PMenuItem {
        text: "Pages in a separate window"
        radio: true
        checked: Workspace.settings.pagesWindow
        shortcutText: menu.layout === "one" ? "Ctrl+\\" : ""
        onTriggered: menu.action("layout-windows")
    }
    PMenuSeparator {}
    PMenuItem { text: "Show cursor on pages"; iconName: "currentLocation"; shortcutText: "Ctrl+Enter"; onTriggered: menu.action("reveal") }
    PMenuItem {
        text: Workspace.settings.authorMargin ? "Hide authors in margin" : "Show authors in margin"
        iconName: "palette"
        onTriggered: menu.action("margin")
    }
    PMenuSeparator {}
    // Zooming acts on the active side: the source's font or the pages.
    PMenuItem { text: "Zoom in"; iconName: "zoomIn"; shortcutText: "Ctrl++"; onTriggered: menu.action("zoom-in") }
    PMenuItem { text: "Zoom out"; iconName: "zoomOut"; shortcutText: "Ctrl+−"; onTriggered: menu.action("zoom-out") }
    PMenuItem { text: "Actual size"; iconName: "zoomReset"; shortcutText: "Ctrl+0"; onTriggered: menu.action("zoom-reset") }
}
