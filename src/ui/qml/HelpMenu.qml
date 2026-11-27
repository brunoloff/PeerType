import QtQuick
import PeerType

PMenu {
    id: menu
    signal action(string name)
    PMenuItem { text: "Typst documentation"; iconName: "externalLink"; onTriggered: menu.action("docs") }
    PMenuItem { text: "Keyboard shortcuts"; iconName: "keyboard"; shortcutText: "Ctrl+K"; onTriggered: menu.action("palette") }
    PMenuSeparator {}
    PMenuItem { text: "About PeerType"; iconName: "infoCircle"; onTriggered: menu.action("about") }
}
