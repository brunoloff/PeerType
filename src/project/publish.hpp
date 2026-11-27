#pragma once

#include "doc/attribution.hpp"
#include "git/git.hpp"

#include <QByteArray>
#include <QString>

#include <optional>

namespace peertype::project {

// Where a project's commits go: its repository, the folder's place in it, the branch, and the
// commit the session's text is based on with that commit's text files.
struct Target {
    git::Repository repository;
    QString prefix;
    QString branch;
    QString remote{QStringLiteral("origin")};
    QByteArray base;
    doc::Texts baseTexts;
};

// The tree of base with the folder's text files replaced by texts: files that were text in
// base and are gone from texts are removed; everything else (binaries, other folders) stays.
[[nodiscard]] QByteArray treeWithTexts(const Target &target, const doc::Texts &texts);

// An autosave commit on top of parent (or base): the texts, with the authors as co-authors.
[[nodiscard]] QByteArray commitAutosave(const Target &target, const QByteArray &parent,
                                        const doc::Texts &texts,
                                        const std::vector<doc::Author> &authors,
                                        const git::Signature &committer);

// The key commit messages are given under for an author: "Name <email>".
[[nodiscard]] QString authorKey(const QString &name, const QString &email);
// "Edit main.typ", "Edit a.typ and b.typ", "Edit 4 files".
[[nodiscard]] QString defaultMessage(const doc::Texts &before, const doc::Texts &after);

// One commit per stage on top of base, each authored by its stage's author, with the message
// given for that author or a default one; returns the last, or base when there are no stages.
[[nodiscard]] QByteArray commitStages(const Target &target, const std::vector<doc::Stage> &stages,
                                      const git::Signature &committer,
                                      const std::map<QString, QString> &messages = {});

// The trailer PeerType ends its commit messages with, so the history can tell its pushes apart.
inline const QString peertypeTrailer = QStringLiteral("Pushed-with: PeerType");
[[nodiscard]] QString withTrailer(const QString &message);

// The local name of the autosave branch for a branch.
[[nodiscard]] QString liveRef(const QString &branch);

enum class PublishStatus { Pushed, Diverged };
struct PublishOutcome {
    PublishStatus status{PublishStatus::Pushed};
    QByteArray remoteTip; // for Diverged: what the remote has now
};

// Brings the branch to tip: pushes to the remote (never forcing) when it still has base or
// does not have the branch, and moves the local branch along (with the index when the branch is
// checked out and its index had nothing staged). Diverged when the remote has commits tip lacks.
// Without a remote, only the local branch moves.
PublishOutcome publish(const Target &target, const QByteArray &tip);

// Pushes the autosave branch, replacing what is there (it is a safety net, not history).
void publishLive(const Target &target, const QByteArray &tip);

// Moves the local branch from base to tip after someone else pushed (and fetched it); false
// when the local branch is somewhere else.
bool fastForward(const Target &target, const QByteArray &tip);

// The files of a commit's text files under the target's prefix.
[[nodiscard]] doc::Texts textsAt(const Target &target, const QByteArray &commit);
// All of a commit's files under the target's prefix, as bytes.
[[nodiscard]] std::map<QString, QByteArray> filesAt(const Target &target, const QByteArray &commit);

// Merges tip (based on base) with the remote's tip: texts three-way, everything else from the
// remote. Returns the merge commit and the merged texts.
struct MergeResult {
    QByteArray commit;
    doc::Texts texts;
    bool conflicts{false};
};
// Conflicts are marked with oursLabel and "origin/main (authors, time)".
[[nodiscard]] MergeResult
mergeWithRemote(const Target &target, const QByteArray &tip, const QByteArray &remoteTip,
                const git::Signature &committer,
                const QString &oursLabel = QStringLiteral("This session"));

// What the remote has that base lacks.
struct RemoteNews {
    int commits{0};
    QStringList authors;
    QString label; // "origin/main (Bruno, 11:40)"
};
// Fetches and compares; zero commits when the remote has nothing new (or there is no remote).
[[nodiscard]] RemoteNews checkRemote(const Target &target);

} // namespace peertype::project
