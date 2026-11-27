import QtQuick
import PeerType

PMenu {
    id: menu
    signal action(string name)
    PMenuItem { text: Workspace.session.active ? "Share…" : "Start a session…"; iconName: "share"; onTriggered: menu.action("share") }
    PMenuItem { text: "Join with a code…"; iconName: "usersPlus"; onTriggered: menu.action("join") }
    PMenuItem { text: "Save and push"; iconName: "cloudUpload"; shortcutText: "Ctrl+S"; onTriggered: menu.action("push") }
    PMenuSeparator {}
    PMenuItem { text: "History"; iconName: "history"; onTriggered: menu.action("history") }
    PMenuItem { text: "History of this file"; iconName: "fileText"; onTriggered: menu.action("historyFile") }
    PMenuSeparator {}
    PMenuItem { text: "Leave the session"; iconName: "logout"; enabled: Workspace.session.active; onTriggered: menu.action("leave") }
}
