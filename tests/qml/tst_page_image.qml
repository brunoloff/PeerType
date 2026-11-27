import QtQuick
import QtTest
import "../../src/ui/qml"

// The preview's page picture keeps showing the last version until the next is ready.

Item {
    width: 400; height: 400
    PageImage { id: pic; anchors.fill: parent }
    TestCase {
        name: "PageImage"
        when: windowShown
        function visibleLayer() { for (let i = 0; i < pic.children.length; ++i) if (pic.children[i].visible) return pic.children[i]; return null }
        function test_neverBlank() {
            pic.pixelWidth = 300
            pic.source = Qt.resolvedUrl("../../deploy/icons/peertype-256.png")
            tryVerify(() => visibleLayer() && visibleLayer().source == Qt.resolvedUrl("../../deploy/icons/peertype-256.png"))
            pic.source = Qt.resolvedUrl("../../deploy/icons/peertype.svg")
            // straight after the change, a ready picture is still shown
            verify(visibleLayer().status === Image.Ready)
            tryVerify(() => visibleLayer().source == Qt.resolvedUrl("../../deploy/icons/peertype.svg"))
            pic.pixelWidth = 150
            verify(visibleLayer().status === Image.Ready)
            tryVerify(() => visibleLayer().sourceSize.width === 150)
            compare(visibleLayer().source, Qt.resolvedUrl("../../deploy/icons/peertype.svg"))
        }
        function test_failedLoadKeepsPicture() {
            pic.pixelWidth = 200
            pic.source = Qt.resolvedUrl("../../deploy/icons/peertype.svg")
            tryVerify(() => visibleLayer() && visibleLayer().status === Image.Ready)
            pic.source = Qt.resolvedUrl("missing.png")
            wait(300)
            verify(visibleLayer().status === Image.Ready)
            compare(visibleLayer().source, Qt.resolvedUrl("../../deploy/icons/peertype.svg"))
        }
    }
}
