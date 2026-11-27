// Bringing a merge with the remote into the live document.
#include "git/git.hpp"
#include "session/scribe.hpp"

#include <set>

namespace peertype::session {
namespace {

// What a file should become: the merge's text, carrying over what the session typed since the
// squash (current differs from ours) with a three-way merge.
std::optional<QString> mergedText(const std::optional<QString> &ours,
                                  const std::optional<QString> &current,
                                  const std::optional<QString> &merged) {
    if (ours == current || !current || !merged)
        return merged;
    if (ours == merged)
        return current;
    return git::mergeTexts(ours.value_or(QString()), *current, *merged, QStringLiteral("session"),
                           QStringLiteral("remote"))
        .text;
}

std::optional<QString> lookup(const doc::Texts &texts, const QString &path) {
    const auto found = texts.find(path);
    return found == texts.end() ? std::nullopt : std::optional(found->second);
}

} // namespace

// The merge's changes are made by a client of their own, which the new snapshot covers, so
// they are part of the base and never attributed to anyone in the session.
void Scribe::applyMerge(const doc::Texts &ours, const doc::Texts &merged, doc::Snapshot snapshot) {
    doc::ProjectDoc merger;
    if (!merger.apply(project_.doc().update()))
        return;
    const doc::Texts current = project_.doc().texts();
    std::set<QString> paths;
    for (const doc::Texts *texts : {&ours, &merged, &current})
        for (const auto &[path, text] : *texts)
            paths.insert(path);
    for (const QString &path : paths) {
        const std::optional<QString> now = lookup(current, path);
        const std::optional<QString> wanted =
            mergedText(lookup(ours, path), now, lookup(merged, path));
        if (wanted == now)
            continue;
        if (!wanted) {
            merger.removeFile(path);
        } else if (!now) {
            merger.addFile(path, *wanted);
        } else {
            const doc::FileChange change = doc::textDifference(path, *now, *wanted);
            merger.edit(path, change.position, change.removed, change.inserted);
        }
    }
    project_.applyRemote(merger.update(project_.doc().stateVector()));
    snapshot.state[merger.client()] = merger.snapshot().state[merger.client()];
    if (const auto logged = merger.deletions(); logged.contains(merger.client()))
        snapshot.deleted.add(logged.at(merger.client()));
    since_ = snapshot;
}

} // namespace peertype::session
