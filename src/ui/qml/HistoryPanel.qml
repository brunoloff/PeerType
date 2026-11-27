import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import PeerType

// The branch's history: what is not pushed yet, then each push with its commits, one per
// author. Choosing a commit shows it beside the list.
Item {
    id: panel
    property string currentFile
    onVisibleChanged: if (visible) { Workspace.history.file = currentFile; Workspace.history.refresh() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            UiText { text: "History"; font.weight: Font.Medium; Layout.fillWidth: true }
            UiText { text: Workspace.history.branch; color: Theme.faint; font.pixelSize: Theme.small }
        }
        Segmented {
            options: ["All", "This file", "Mine"]
            current: Workspace.history.filter
            onChosen: index => { Workspace.history.file = panel.currentFile; Workspace.history.filter = index }
        }
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 4
            clip: true
            contentHeight: column.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ColumnLayout {
                id: column
                width: parent.width
                spacing: 4

                SectionTitle { text: "Not pushed yet"; visible: unpushed.visible }
                Item {
                    id: unpushed
                    visible: Workspace.scribe.unpushedAuthors.length > 0
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    implicitHeight: unpushedText.implicitHeight + 16
                    Shape {
                        anchors.fill: parent
                        ShapePath {
                            strokeColor: Theme.borderStrong
                            strokeWidth: 1
                            strokeStyle: ShapePath.DashLine
                            dashPattern: [4, 3]
                            fillColor: "transparent"
                            PathRectangle { x: 0.5; y: 0.5; width: unpushed.width - 1; height: unpushed.height - 1; radius: Theme.radius }
                        }
                    }
                    ColumnLayout {
                        id: unpushedText
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 2
                        Row {
                            spacing: 5
                            Icon { name: "clock"; size: 14; color: Theme.muted; anchors.verticalCenter: parent.verticalCenter }
                            UiText {
                                color: Theme.muted
                                text: (Workspace.scribe.autosavedAt !== "" ? "Autosaved " + Workspace.scribe.autosavedAt : "Edited")
                                      + " · " + Workspace.scribe.unpushedAuthors.join(", ")
                            }
                        }
                        UiText {
                            text: Workspace.scribe.status === "conflicts" ? "Pushes once the conflicts are resolved"
                                  : "Pushes after a minute of quiet"
                            font.pixelSize: Theme.small
                            color: Theme.faint
                        }
                    }
                }

                Repeater {
                    model: Workspace.history.groups
                    delegate: ColumnLayout {
                        id: group
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 2
                        SectionTitle { text: group.modelData.title; Layout.topMargin: 6 }
                        Item {
                            Layout.fillWidth: true
                            implicitHeight: commits.implicitHeight
                            Rectangle { x: 4; width: 2; height: parent.height; color: Theme.border }
                            ColumnLayout {
                                id: commits
                                x: 14
                                width: parent.width - 14
                                spacing: 1
                                Repeater {
                                    model: group.modelData.commits
                                    delegate: CommitRow { Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }

                UiText {
                    visible: Workspace.history.groups.length === 0
                    text: Workspace.history.branch === "" ? "This folder is not in a git repository."
                                                          : "No commits here yet."
                    color: Theme.faint
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
