#pragma once

#include "git/git.hpp"
#include "project/history.hpp"

#include <vector>

namespace peertype::project {

// What changed from one commit to another, for the history: changed text files with their
// lines, and files added, removed or binary by their size only (a first commit can add a
// whole project, and nobody reads it line by line). Only changed text files are read.
// An empty before is the empty tree (a first commit).
[[nodiscard]] std::vector<FileDiff> commitDiff(const git::Repository &repository,
                                               const QString &prefix, const QByteArray &before,
                                               const QByteArray &after, int context = 3);

} // namespace peertype::project
