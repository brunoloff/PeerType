import QtQuick
import PeerType

// A small tinted label: "neutral", "accent", "success", "warning", "danger", or a person's colour.
Rectangle {
    id: badge
    property string text
    property string iconName: ""
    property string tone: "neutral"
    property int person: -1
    property bool clickable: false
    signal clicked()

    readonly property color ink: person >= 0 ? Theme.personInkOf(person)
                                 : tone === "accent" ? Theme.accentText
                                 : tone === "success" ? Theme.successText
                                 : tone === "warning" ? Theme.warningText
                                 : tone === "danger" ? Theme.dangerText : Theme.muted
    implicitWidth: row.implicitWidth + 20
    implicitHeight: 24
    radius: Theme.radius
    color: person >= 0 ? Theme.personPaleOf(person)
           : tone === "accent" ? Theme.accentBg
           : tone === "success" ? Theme.successBg
           : tone === "warning" ? Theme.warningBg
           : tone === "danger" ? Theme.dangerBg : Theme.neutral
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5
        Icon { visible: badge.iconName !== ""; name: badge.iconName; size: 14; color: badge.ink; anchors.verticalCenter: parent.verticalCenter }
        Text { text: badge.text; color: badge.ink; font.family: Theme.sansFont; font.pixelSize: Theme.small; anchors.verticalCenter: parent.verticalCenter }
    }
    HoverHandler { enabled: badge.clickable; cursorShape: Qt.PointingHandCursor }
    TapHandler { enabled: badge.clickable; onTapped: badge.clicked() }
}
