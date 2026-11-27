#include "ui/history_model.hpp"

#include "project/async.hpp"
#include "project/commit_diff.hpp"
#include "project/history.hpp"
#include "project/publish.hpp"

#include <QDateTime>

#include <algorithm>

namespace peertype::ui {
namespace {

constexpr int maxCommits = 300;
constexpr int maxDiffLines = 4000;

QString kindName(text::DiffLine::Kind kind) {
    switch (kind) {
    case text::DiffLine::Kind::Added:
        return QStringLiteral("added");
    case text::DiffLine::Kind::Removed:
        return QStringLiteral("removed");
    case text::DiffLine::Kind::Same:
        break;
    }
    return QStringLiteral("same");
}

QString changeName(project::FileDiff::Change change) {
    switch (change) {
    case project::FileDiff::Change::Added:
        return QStringLiteral("added");
    case project::FileDiff::Change::Removed:
        return QStringLiteral("removed");
    case project::FileDiff::Change::Modified:
        break;
    }
    return QStringLiteral("modified");
}

} // namespace

HistoryModel::HistoryModel(project::Project &project, QObject *parent)
    : QObject(parent), project_(project) {
    connect(&project_, &project::Project::opened, this, [this] {
        clearSelection();
        refresh();
    });
}

std::optional<project::Target> HistoryModel::target() const {
    const auto &repository = project_.repository();
    if (!repository)
        return std::nullopt;
    return project::Target{*repository,
                           project_.prefix(),
                           repository->currentBranch().value_or(QString()),
                           QStringLiteral("origin"),
                           project_.doc().base(),
                           {}};
}

void HistoryModel::setFilter(int filter) {
    filter_ = filter;
    refresh();
}

void HistoryModel::setFile(const QString &file) {
    if (file_ == file)
        return;
    file_ = file;
    if (filter_ == ThisFile)
        refresh();
}

QVariantMap HistoryModel::describe(const git::CommitInfo &commit) const {
    return {
        {QStringLiteral("hash"), QString::fromLatin1(commit.hash)},
        {QStringLiteral("short"), QString::fromLatin1(commit.hash.left(7))},
        {QStringLiteral("subject"), commit.subject},
        {QStringLiteral("author"), commit.author.name},
        {QStringLiteral("email"), commit.author.email},
        {QStringLiteral("committer"), commit.committer.name},
        {QStringLiteral("color"), project::personColor(commit.author.name, commit.author.email)},
        {QStringLiteral("added"), commit.added},
        {QStringLiteral("removed"), commit.removed},
        {QStringLiteral("merge"), commit.isMerge()},
        {QStringLiteral("byScribe"), project::madeByScribe(commit)},
        {QStringLiteral("time"),
         project::timeLabel(commit.commitTime, QDateTime::currentDateTime())}};
}

void HistoryModel::refresh() {
    groups_.clear();
    commits_.clear();
    const std::optional<project::Target> where = target();
    branch_ = where ? where->branch : QString();
    if (where && !project_.doc().base().isEmpty()) {
        const QString folder =
            where->prefix.isEmpty() ? QString() : where->prefix + QLatin1Char('/');
        const QString path =
            filter_ == ThisFile && !file_.isEmpty() ? folder + file_ : where->prefix;
        commits_ =
            where->repository.log(QString::fromLatin1(project_.doc().base()), maxCommits, path);
        if (filter_ == Mine)
            std::erase_if(commits_, [this](const git::CommitInfo &c) {
                return c.author.email != project_.me().email || c.author.name != project_.me().name;
            });
    }
    for (const project::HistoryGroup &group :
         project::groupHistory(commits_, QDateTime::currentDateTime())) {
        QVariantList commits;
        for (const git::CommitInfo &commit : group.commits)
            commits.append(describe(commit));
        groups_.append(QVariantMap{{QStringLiteral("title"), group.title},
                                   {QStringLiteral("commits"), commits}});
    }
    emit groupsChanged();
}

QVariantList HistoryModel::describeDiffs(const std::vector<project::FileDiff> &diffs) {
    QVariantList files;
    int budget = maxDiffLines;
    for (const project::FileDiff &diff : diffs) {
        QVariantList lines;
        for (const text::DiffLine &line : diff.lines) {
            if (budget-- <= 0)
                break;
            lines.append(QVariantMap{{QStringLiteral("kind"), kindName(line.kind)},
                                     {QStringLiteral("old"), line.oldLine},
                                     {QStringLiteral("new"), line.newLine},
                                     {QStringLiteral("text"), line.text}});
        }
        files.append(QVariantMap{{QStringLiteral("path"), diff.path},
                                 {QStringLiteral("change"), changeName(diff.change)},
                                 {QStringLiteral("bytes"), diff.bytes},
                                 {QStringLiteral("added"), diff.added},
                                 {QStringLiteral("removed"), diff.removed},
                                 {QStringLiteral("lines"), lines}});
    }
    return files;
}

// The commit shows at once; its changes follow when read, off the interface thread (a commit
// can add a whole project), unless another commit was chosen meanwhile.
void HistoryModel::select(const QString &hash) {
    const std::optional<project::Target> where = target();
    const auto commit =
        std::find_if(commits_.begin(), commits_.end(),
                     [&hash](const git::CommitInfo &c) { return c.hash == hash.toLatin1(); });
    if (!where || commit == commits_.end())
        return;
    const int request = ++selectRequest_;
    selected_ = describe(*commit);
    selected_[QStringLiteral("comparing")] = false;
    selected_[QStringLiteral("loading")] = true;
    emit selectedChanged();
    const QByteArray parent = commit->parents.empty() ? QByteArray() : commit->parents.front();
    project::runAsync(
        this,
        [repository = where->repository, prefix = where->prefix, parent, after = commit->hash] {
            return project::commitDiff(repository, prefix, parent, after);
        },
        [this, request](const std::vector<project::FileDiff> &diffs) {
            if (request != selectRequest_)
                return;
            selected_[QStringLiteral("files")] = describeDiffs(diffs);
            selected_[QStringLiteral("loading")] = false;
            emit selectedChanged();
        });
}

void HistoryModel::compareWithNow(const QString &hash) {
    const std::optional<project::Target> where = target();
    const auto commit =
        std::find_if(commits_.begin(), commits_.end(),
                     [&hash](const git::CommitInfo &c) { return c.hash == hash.toLatin1(); });
    if (!where || commit == commits_.end())
        return;
    ++selectRequest_; // a selection still being read is no longer wanted
    selected_ = describe(*commit);
    selected_[QStringLiteral("comparing")] = true;
    selected_[QStringLiteral("files")] = describeDiffs(
        project::diffTexts(project::textsAt(*where, hash.toLatin1()), project_.doc().texts()));
    emit selectedChanged();
}

void HistoryModel::restore(const QString &hash) {
    const std::optional<project::Target> where = target();
    if (!where)
        return;
    const doc::Texts then = project::textsAt(*where, hash.toLatin1());
    // Not as the editor's edits: an editor showing a file must take the restored text.
    for (const doc::FileChange &change : doc::differences(project_.doc().texts(), then)) {
        if (change.kind == doc::FileChange::Kind::Added)
            project_.addFile(change.path, change.inserted);
        else if (change.kind == doc::FileChange::Kind::Removed)
            project_.removeFile(change.path);
        else if (const auto found = then.find(change.path); found != then.end())
            project_.replaceText(change.path, found->second);
    }
}

void HistoryModel::clearSelection() {
    ++selectRequest_;
    selected_.clear();
    emit selectedChanged();
}

} // namespace peertype::ui
