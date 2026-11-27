import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PeerType

// The column of panel icons on the left, with Settings at the bottom.
Rectangle {
    id: rail
    property string current
    signal chosen(string name)
    signal settingsRequested()
    implicitWidth: Theme.railWidth
    color: Theme.surface

    component RailButton: Rectangle {
        id: button
        property string iconName
        property string panel
        property string tip
        signal pressed()
        width: 32
        height: 32
        radius: Theme.radius
        Layout.alignment: Qt.AlignHCenter
        color: rail.current === panel ? Theme.neutral : hover.hovered ? Theme.hover : "transparent"
        Icon {
            anchors.centerIn: parent
            name: button.iconName
            size: 18
            color: rail.current === button.panel ? Theme.ink : Theme.muted
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: button.pressed() }
        ToolTip.visible: hover.hovered
        ToolTip.delay: 500
        ToolTip.text: tip
        Accessible.role: Accessible.Button
        Accessible.name: tip
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        spacing: 6
        RailButton { iconName: "files"; panel: "files"; tip: "Files"; onPressed: rail.chosen(panel) }
        RailButton { iconName: "listTree"; panel: "outline"; tip: "Outline"; onPressed: rail.chosen(panel) }
        RailButton { iconName: "search"; panel: "search"; tip: "Search the project"; onPressed: rail.chosen(panel) }
        RailButton { iconName: "palette"; panel: "style"; tip: "Document style"; onPressed: rail.chosen(panel) }
        RailButton { iconName: "history"; panel: "history"; tip: "History"; onPressed: rail.chosen(panel) }
        Item { Layout.fillHeight: true }
        RailButton { iconName: "settings"; panel: "settings"; tip: "Settings"; onPressed: rail.settingsRequested() }
    }
}
