pragma Singleton

import QtQuick

// The "Paper" design (the mockups of 2026-11-26), shared with PeerChalk's palette: warm paper
// surfaces, hairline borders, one ink, and a few semantic tints.
QtObject {
    // Surfaces, from the desk up.
    readonly property color desk: "#ECEAE4"       // behind the preview's pages
    readonly property color background: "#F7F6F2" // panels beside the editor
    readonly property color surface: "#FFFFFF"    // editor, cards, dialogs
    readonly property color neutral: "#F1EFE8"    // selected rows, quiet fills
    readonly property color hover: "#F3F1EC"

    // Lines.
    readonly property color border: "#E7E4DD"
    readonly property color borderStrong: "#D3D1C7"

    // Text.
    readonly property color ink: "#1C1B19"
    readonly property color muted: "#5E5B55"   // supporting text
    readonly property color faint: "#8A867E"   // captions, placeholders, line numbers

    // Semantic tints: a pale background and the text that sits on it.
    readonly property color accentBg: "#E6F1FB"
    readonly property color accentText: "#0C447C"
    readonly property color accent: "#2F5BEA"
    readonly property color successBg: "#EAF3DE"
    readonly property color successText: "#3B6D11"
    readonly property color warningBg: "#FAEEDA"
    readonly property color warningText: "#854F0B"
    readonly property color warningBorder: "#EF9F27"
    readonly property color dangerBg: "#FCEBEB"
    readonly property color dangerText: "#A32D2D"
    readonly property color dangerBorder: "#F09595"
    readonly property color remoteBg: "#FAECE7"
    readonly property color remoteText: "#712B13"
    readonly property color dim: "#59000000"

    // Syntax.
    readonly property color syntaxHeading: "#185FA5"
    readonly property color syntaxMath: "#993556"
    readonly property color syntaxFunction: "#534AB7"
    readonly property color syntaxString: "#3B6D11"

    // People: a pale fill, the ink on it, and a mid tone for cursors and margins. The same
    // index everywhere (sessions and history give each person one).
    readonly property var personFill: ["#CECBF6", "#9FE1CB", "#F5C4B3", "#F4C0D1", "#FAC775",
                                       "#B5D4F4", "#C0DD97", "#F7C1C1"]
    readonly property var personInk: ["#3C3489", "#085041", "#712B13", "#72243E", "#633806",
                                      "#0C447C", "#27500A", "#791F1F"]
    readonly property var personMid: ["#7F77DD", "#1D9E75", "#D85A30", "#D4537E", "#BA7517",
                                      "#378ADD", "#639922", "#E24B4A"]
    readonly property var personPale: ["#EEEDFE", "#E1F5EE", "#FAECE7", "#FBEAF0", "#FAEEDA",
                                       "#E6F1FB", "#EAF3DE", "#FCEBEB"]
    function personColor(index) { return personMid[(index % 8 + 8) % 8] }
    function personFillOf(index) { return personFill[(index % 8 + 8) % 8] }
    function personInkOf(index) { return personInk[(index % 8 + 8) % 8] }
    function personPaleOf(index) { return personPale[(index % 8 + 8) % 8] }

    // Type.
    readonly property string sansFont: "Inter Variable"
    readonly property string monoFont: "JetBrains Mono"
    readonly property string iconFont: "tabler-icons"
    readonly property int caption: 11
    readonly property int small: 12
    readonly property int body: 13
    readonly property int title: 16
    readonly property int display: 22
    readonly property int editorSize: 14

    // Shape and rhythm.
    readonly property int radius: 8
    readonly property int cardRadius: 12
    readonly property int menuRadius: 10
    readonly property int rowRadius: 6
    readonly property int controlHeight: 28
    readonly property int railWidth: 44
    readonly property int gap: 12
}
