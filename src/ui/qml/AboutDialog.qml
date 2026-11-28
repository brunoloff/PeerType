import QtQuick
import QtQuick.Layouts
import PeerType

PDialog {
    id: dialog
    title: "PeerType"
    subtitle: "Write Typst together, peer to peer. Your projects stay plain git repositories."
    cardWidth: 400
    UpdateStatus { Layout.fillWidth: true }
    UiText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        color: Theme.muted
        font.pixelSize: Theme.small
        text: "Typst 0.15.1 (Apache-2.0), Yrs, p2p-discovery-connect and Qt. Inter and JetBrains Mono (OFL) and Tabler icons (MIT)."
    }
    RowLayout {
        Layout.fillWidth: true
        Item { Layout.fillWidth: true }
        PButton { text: "Done"; onClicked: dialog.close() }
    }
}
