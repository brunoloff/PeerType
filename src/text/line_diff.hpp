#pragma once

#include <QString>
#include <QStringList>

#include <vector>

namespace peertype::text {

// One line of a diff. Line numbers count from 1; 0 where the line has no side there.
struct DiffLine {
    enum class Kind { Same, Added, Removed };
    Kind kind{Kind::Same};
    int oldLine{0};
    int newLine{0};
    QString text;
    bool operator==(const DiffLine &) const = default;
};

// The lines that turn before into after, shortest edit first (Myers' algorithm).
[[nodiscard]] std::vector<DiffLine> diffLines(const QString &before, const QString &after);

// Only the changed lines and `context` unchanged lines around each change; runs of skipped
// lines are left out (callers show a gap where line numbers jump).
[[nodiscard]] std::vector<DiffLine> withContext(const std::vector<DiffLine> &lines, int context);

struct DiffCounts {
    int added{0};
    int removed{0};
};
[[nodiscard]] DiffCounts countChanges(const QString &before, const QString &after);

// Lines without their terminators; a final newline does not make an empty last line.
[[nodiscard]] QStringList splitLines(const QString &text);

} // namespace peertype::text
