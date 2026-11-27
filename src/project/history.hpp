#pragma once

#include "doc/project_doc.hpp"
#include "git/git.hpp"
#include "text/line_diff.hpp"

#include <QDateTime>

#include <vector>

namespace peertype::project {

// Commits that went out together: one push of a session's scribe (consecutive commits by one
// committer within a few minutes), or a commit made with git elsewhere.
struct HistoryGroup {
    QString title; // "Today, 14:02 · pushed by Ana"
    std::vector<git::CommitInfo> commits;
};

[[nodiscard]] std::vector<HistoryGroup> groupHistory(const std::vector<git::CommitInfo> &commits,
                                                     const QDateTime &now);
// "Today, 14:02", "Yesterday, 09:10", "26 Nov, 09:10", "26 Nov 2025".
[[nodiscard]] QString timeLabel(qint64 seconds, const QDateTime &now);
// Whether a session's scribe made the commit: PeerType marks its commits with a trailer, and a
// commit whose committer is not its author was made for someone.
[[nodiscard]] bool madeByScribe(const git::CommitInfo &commit);

struct FileDiff {
    enum class Change { Modified, Added, Removed };
    QString path;
    std::vector<text::DiffLine> lines; // with context; none for files shown by size
    int added{0};
    int removed{0};
    Change change{Change::Modified};
    qint64 bytes{-1}; // the file's size, for files shown by size; else -1
};
// The files that differ between two sets of texts, in path order.
[[nodiscard]] std::vector<FileDiff> diffTexts(const doc::Texts &before, const doc::Texts &after,
                                              int context = 3);

} // namespace peertype::project
