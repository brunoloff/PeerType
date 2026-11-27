#pragma once

#include <QString>

#include <optional>

namespace peertype::typst {

// What text a place is in: formatting applies in markup only.
enum class TextMode { Markup, Math, Code, Raw };

// The styles in effect at a place of a Typst text (the toolbar shows them).
struct Styles {
    TextMode mode{TextMode::Markup};
    bool bold{false};
    bool italic{false};
    bool underline{false};
    bool strike{false};
    bool highlight{false};
    bool code{false};
    bool superscript{false};
    bool subscript{false};
    bool math{false};
    bool displayMath{false};
    bool link{false};
    bool footnote{false};
    bool quote{false};
    int heading{0}; // the heading's level, or 0
    int list{0};    // 1 bullet, 2 numbered, 3 term list, else 0
};

// The toolbar's commands (in the engine's PT_FORMAT_* order).
enum class FormatCommand {
    Bold,
    Italic,
    Underline,
    Strike,
    Highlight,
    Code,
    Superscript,
    Subscript,
    Math,
    DisplayMath,
    Link,
    Footnote,
    Paragraph,
    Heading,
    Bullet,
    Numbered,
    Quote
};

// An edit: [start, end) of the text becomes text, after which [selectionStart, selectionEnd)
// is to be selected. UTF-16 positions.
struct FormatEdit {
    qsizetype start{0};
    qsizetype end{0};
    QString text;
    qsizetype selectionStart{0};
    qsizetype selectionEnd{0};
};

// The styles at a UTF-16 position (default styles if the engine cannot tell).
[[nodiscard]] Styles stylesAt(const QString &text, qsizetype position);
// The edit of a command with [start, end) selected, switching its style on, or off where the
// selection is in it; none where it does not apply (in code, say). level: a heading's, 1 to 6.
[[nodiscard]] std::optional<FormatEdit> formatEdit(const QString &text, qsizetype start,
                                                   qsizetype end, FormatCommand command,
                                                   int level = 0);

} // namespace peertype::typst
