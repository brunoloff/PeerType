import QtQuick
import PeerType

PMenu {
    id: menu
    signal action(string name)
    PMenuItem { text: "Undo"; iconName: "arrowBackUp"; shortcutText: "Ctrl+Z"; onTriggered: menu.action("undo") }
    PMenuItem { text: "Redo"; iconName: "arrowForwardUp"; shortcutText: "Ctrl+Shift+Z"; onTriggered: menu.action("redo") }
    PMenuSeparator {}
    PMenuItem { text: "Cut"; iconName: "cut"; shortcutText: "Ctrl+X"; onTriggered: menu.action("cut") }
    PMenuItem { text: "Copy"; iconName: "copy"; shortcutText: "Ctrl+C"; onTriggered: menu.action("copy") }
    PMenuItem { text: "Paste"; iconName: "clipboard"; shortcutText: "Ctrl+V"; onTriggered: menu.action("paste") }
    PMenuSeparator {}
    PMenuItem { text: "Find"; iconName: "search"; shortcutText: "Ctrl+F"; onTriggered: menu.action("find") }
    PMenuItem { text: "Go to…"; iconName: "keyboard"; shortcutText: "Ctrl+K"; onTriggered: menu.action("palette") }
}
