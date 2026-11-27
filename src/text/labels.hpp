#pragma once

#include <QString>

#include <vector>

namespace peertype::text {

// A replacement in a text: [start, end) becomes text (UTF-16 positions).
struct TextEdit {
    qsizetype start{0};
    qsizetype end{0};
    QString text;
    bool operator==(const TextEdit &) const = default;
};

// Whether a name can be a Typst label that references can name: letters, digits, `_`, `-`,
// `.` and `:`, not ending in `.` or `:`.
[[nodiscard]] bool isLabelName(const QString &name);

// The edits that rename a label in a text: each `<from>` and each reference `@from` (not
// `@from-more`, nor an email address's `a@from`), in order. Empty when either name is not a
// label name.
[[nodiscard]] std::vector<TextEdit> labelRenames(const QString &text, const QString &from,
                                                 const QString &to);

} // namespace peertype::text
