#include "project/publish.hpp"

#include "project/folder_files.hpp"

#include <QDateTime>
#include <QStringList>

#include <set>

namespace peertype::project {
namespace {

QString trackingRef(const Target &target) {
    return QStringLiteral("refs/peertype/remote/") + target.branch;
}

QString trailers(const std::vector<doc::Author> &authors) {
    QStringList lines;
    for (const doc::Author &author : authors)
        lines << QStringLiteral("Co-authored-by: %1 <%2>").arg(author.name, author.email);
    return lines.join(QLatin1Char('\n'));
}

// The authors of what `from` lacks of `to`, newest first, and when the newest was made.
RemoteNews newsBetween(const Target &target, const QByteArray &from, const QByteArray &to) {
    RemoteNews news;
    const auto commits = target.repository.log(QString::fromLatin1(from + ".." + to), 200);
    news.commits = static_cast<int>(commits.size());
    for (const git::CommitInfo &commit : commits)
        if (!commit.isMerge() && !news.authors.contains(commit.author.name))
            news.authors << commit.author.name;
    const QString when = commits.empty() ? QString()
                                         : QDateTime::fromSecsSinceEpoch(commits.front().commitTime)
                                               .toString(QStringLiteral("HH:mm"));
    news.label =
        QStringLiteral("%1/%2 (%3, %4)")
            .arg(target.remote, target.branch, news.authors.join(QStringLiteral(", ")), when);
    return news;
}

} // namespace

QString withTrailer(const QString &message) {
    return message +
           (message.contains(QStringLiteral("\n\n")) ? QStringLiteral("\n")
                                                     : QStringLiteral("\n\n")) +
           peertypeTrailer;
}

QString authorKey(const QString &name, const QString &email) {
    return QStringLiteral("%1 <%2>").arg(name, email);
}

QString defaultMessage(const doc::Texts &before, const doc::Texts &after) {
    QStringList changed;
    for (const doc::FileChange &change : doc::differences(before, after))
        changed << change.path;
    if (changed.size() > 2)
        return QStringLiteral("Edit %1 files").arg(changed.size());
    return QStringLiteral("Edit ") + changed.join(QStringLiteral(" and "));
}

namespace {

// What git keeps for the folder's text files when building a tree.
git::TreeFiles textFiles(const Target &target, const doc::Texts &texts) {
    git::TreeFiles files = target.base.isEmpty()
                               ? git::TreeFiles()
                               : target.repository.files(target.base, target.prefix);
    std::erase_if(files, [&](const auto &entry) {
        return target.baseTexts.contains(entry.first) || texts.contains(entry.first);
    });
    for (const auto &[path, text] : texts)
        files[path] = {QStringLiteral("100644"), target.repository.writeBlob(text.toUtf8())};
    return files;
}

bool checkedOut(const Target &target) { return target.repository.currentBranch() == target.branch; }

// Moves the local branch from where it is to tip if tip contains it.
bool moveLocalBranch(const Target &target, const QByteArray &tip) {
    const QString ref = QStringLiteral("refs/heads/") + target.branch;
    const std::optional<QByteArray> local = target.repository.resolve(ref);
    if (local && !target.repository.isAncestor(*local, tip))
        return false;
    // When the branch is checked out its index follows, unless something was staged.
    const bool resetIndex =
        local && checkedOut(target) &&
        target.repository
                .run({QStringLiteral("diff-index"), QStringLiteral("--cached"),
                      QStringLiteral("--quiet"), QString::fromLatin1(*local), QStringLiteral("--")},
                     {}, {0, 1})
                .exitCode == 0;
    if (!target.repository.updateRef(ref, tip, local.value_or(QByteArray())))
        return false;
    if (resetIndex)
        target.repository.run({QStringLiteral("read-tree"), QString::fromLatin1(tip)});
    return true;
}

} // namespace

QByteArray treeWithTexts(const Target &target, const doc::Texts &texts) {
    return target.repository.replaceSubtree(target.base, target.prefix, textFiles(target, texts));
}

QByteArray commitAutosave(const Target &target, const QByteArray &parent, const doc::Texts &texts,
                          const std::vector<doc::Author> &authors,
                          const git::Signature &committer) {
    const QByteArray from = parent.isEmpty() ? target.base : parent;
    QString message = QStringLiteral("Autosave by PeerType\n\n") + peertypeTrailer;
    if (!authors.empty())
        message += QStringLiteral("\n") + trailers(authors);
    std::vector<QByteArray> parents;
    if (!from.isEmpty())
        parents.push_back(from);
    return target.repository.commit(
        {treeWithTexts(target, texts), parents, message, committer, committer});
}

QByteArray commitStages(const Target &target, const std::vector<doc::Stage> &stages,
                        const git::Signature &committer,
                        const std::map<QString, QString> &messages) {
    QByteArray tip = target.base;
    doc::Texts previous = target.baseTexts;
    for (const doc::Stage &stage : stages) {
        std::vector<QByteArray> parents;
        if (!tip.isEmpty())
            parents.push_back(tip);
        const git::Signature author{stage.author.name, stage.author.email};
        const auto given = messages.find(authorKey(author.name, author.email));
        const QString message = given != messages.end() && !given->second.trimmed().isEmpty()
                                    ? given->second.trimmed()
                                    : defaultMessage(previous, stage.texts);
        tip = target.repository.commit(
            {treeWithTexts(target, stage.texts), parents, withTrailer(message), author, committer});
        previous = stage.texts;
    }
    return tip;
}

QString liveRef(const QString &branch) {
    return QStringLiteral("refs/heads/peertype/live/") + branch;
}

PublishOutcome publish(const Target &target, const QByteArray &tip) {
    const git::Repository &repository = target.repository;
    if (!repository.hasRemote(target.remote)) {
        moveLocalBranch(target, tip);
        return {};
    }
    for (int attempt = 0; attempt < 5; ++attempt) {
        if (repository.fetch(target.remote, target.branch, trackingRef(target))) {
            const QByteArray remote =
                repository.resolve(trackingRef(target)).value_or(QByteArray());
            if (remote != target.base && !repository.isAncestor(remote, tip))
                return {PublishStatus::Diverged, remote};
        }
        if (repository.push(target.remote, QString::fromLatin1(tip), target.branch) ==
            git::PushResult::Pushed) {
            repository.updateRef(trackingRef(target), tip);
            moveLocalBranch(target, tip);
            return {};
        }
    }
    throw git::GitError(QStringLiteral("git push"), 1, QStringLiteral("the remote kept moving"));
}

void publishLive(const Target &target, const QByteArray &tip) {
    const QString ref = liveRef(target.branch);
    target.repository.updateRef(ref, tip);
    if (target.repository.hasRemote(target.remote))
        target.repository.run({QStringLiteral("push"), QStringLiteral("--quiet"),
                               QStringLiteral("--force"), target.remote,
                               ref + QLatin1Char(':') + ref});
}

bool fastForward(const Target &target, const QByteArray &tip) {
    if (target.repository.hasRemote(target.remote))
        target.repository.fetch(target.remote, target.branch, trackingRef(target));
    return target.repository.resolve(QString::fromLatin1(tip)).has_value() &&
           moveLocalBranch(target, tip);
}

doc::Texts textsAt(const Target &target, const QByteArray &commit) {
    const git::TreeFiles files = target.repository.files(commit, target.prefix);
    std::vector<QByteArray> ids;
    for (const auto &[path, file] : files)
        if (isTextPath(path) && !isHiddenPath(path))
            ids.push_back(file.blob);
    const auto contents = target.repository.blobs(ids);
    Binaries bytes;
    for (const auto &[path, file] : files)
        if (const auto found = contents.find(file.blob);
            isTextPath(path) && !isHiddenPath(path) && found != contents.end())
            bytes[path] = found->second;
    return classify(bytes).texts;
}

MergeResult mergeWithRemote(const Target &target, const QByteArray &tip,
                            const QByteArray &remoteTip, const git::Signature &committer,
                            const QString &oursLabel) {
    const QString theirsLabel = newsBetween(target, target.base, remoteTip).label;
    const doc::Texts ours = textsAt(target, tip);
    const doc::Texts theirs = textsAt(target, remoteTip);
    std::set<QString> paths;
    for (const doc::Texts *texts : {&target.baseTexts, &ours, &theirs})
        for (const auto &[path, text] : *texts)
            paths.insert(path);
    MergeResult result;
    const auto get = [](const doc::Texts &texts, const QString &path) -> std::optional<QString> {
        const auto found = texts.find(path);
        return found == texts.end() ? std::nullopt : std::optional(found->second);
    };
    for (const QString &path : paths) {
        const auto base = get(target.baseTexts, path), o = get(ours, path), t = get(theirs, path);
        if (o == t || o == base) {
            if (t)
                result.texts[path] = *t;
        } else if (t == base) {
            if (o)
                result.texts[path] = *o;
        } else if (!o || !t) {
            result.texts[path] = o ? *o : *t; // deleted on one side, changed on the other: keep it
            result.conflicts = true;
        } else {
            const git::MergeOutcome merged =
                git::mergeTexts(base.value_or(QString()), *o, *t, oursLabel, theirsLabel);
            result.texts[path] = merged.text;
            result.conflicts |= merged.conflicts;
        }
    }
    Target onRemote = target;
    onRemote.base = remoteTip;
    onRemote.baseTexts = theirs;
    result.commit = target.repository.commit(
        {treeWithTexts(onRemote, result.texts),
         {tip, remoteTip},
         withTrailer(QStringLiteral("Merge changes from %1/%2").arg(target.remote, target.branch)),
         committer,
         committer});
    return result;
}

std::map<QString, QByteArray> filesAt(const Target &target, const QByteArray &commit) {
    const git::TreeFiles files = target.repository.files(commit, target.prefix);
    std::vector<QByteArray> ids;
    for (const auto &[path, file] : files)
        if (file.mode != QStringLiteral("160000"))
            ids.push_back(file.blob);
    const auto contents = target.repository.blobs(ids);
    std::map<QString, QByteArray> bytes;
    for (const auto &[path, file] : files)
        if (const auto found = contents.find(file.blob); found != contents.end())
            bytes[path] = found->second;
    return bytes;
}

RemoteNews checkRemote(const Target &target) {
    if (!target.repository.hasRemote(target.remote) ||
        !target.repository.fetch(target.remote, target.branch, trackingRef(target)))
        return {};
    const QByteArray remote = target.repository.resolve(trackingRef(target)).value_or(QByteArray());
    if (remote.isEmpty() || remote == target.base ||
        target.repository.isAncestor(remote, target.base))
        return {};
    return newsBetween(target, target.base, remote);
}

} // namespace peertype::project
