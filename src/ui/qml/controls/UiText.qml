import QtQuick
import PeerType

// Interface text: body size in ink unless told otherwise.
Text {
    font.family: Theme.sansFont
    font.pixelSize: Theme.body
    color: Theme.ink
    elide: Text.ElideRight
    textFormat: Text.PlainText
}
