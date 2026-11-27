#pragma once

#include <QString>

#include <vector>

namespace peertype::text {

// A block git's merge left in a text:
//   <<<<<<< ours label
//   ours
//   =======
//   theirs
//   >>>>>>> theirs label
// Positions are UTF-16 offsets; [start, end) covers the whole block with its final newline.
struct Conflict {
    qsizetype start{0};
    qsizetype end{0};
    QString oursLabel;
    QString ours;
    QString theirsLabel;
    QString theirs;
    int line{0}; // where the block starts, from 1
};

[[nodiscard]] std::vector<Conflict> findConflicts(const QString &text);

enum class Resolution { Ours, Theirs, Both };
// The text that replaces the block.
[[nodiscard]] QString resolved(const Conflict &conflict, Resolution resolution);

} // namespace peertype::text
