#include "project/history.hpp"

#include <QTimeZone>

#include <cstdlib>
#include <set>

namespace peertype::project {
namespace {

constexpr qint64 pushWindow = 5 * 60;

bool samePush(const git::CommitInfo &first, const git::CommitInfo &next) {
    return madeByScribe(first) && madeByScribe(next) &&
           first.committer.email == next.committer.email &&
           first.committer.name == next.committer.name &&
           std::abs(first.commitTime - next.commitTime) <= pushWindow;
}

QString titleOf(const std::vector<git::CommitInfo> &commits, const QDateTime &now) {
    const git::CommitInfo &newest = commits.front();
    const QString when = timeLabel(newest.commitTime, now);
    if (madeByScribe(newest) || newest.isMerge())
        return when + QStringLiteral(" · pushed by ") + newest.committer.name;
    return when + QStringLiteral(" · committed with git");
}

} // namespace

bool madeByScribe(const git::CommitInfo &commit) {
    return commit.viaPeerType || commit.author.email != commit.committer.email ||
           commit.author.name != commit.committer.name;
}

QString timeLabel(qint64 seconds, const QDateTime &now) {
    const QDateTime when = QDateTime::fromSecsSinceEpoch(seconds, now.timeZone());
    const QString time = when.toString(QStringLiteral("HH:mm"));
    const qint64 days = when.date().daysTo(now.date());
    if (days == 0)
        return QStringLiteral("Today, ") + time;
    if (days == 1)
        return QStringLiteral("Yesterday, ") + time;
    if (when.date().year() == now.date().year())
        return when.toString(QStringLiteral("d MMM, ")) + time;
    return when.toString(QStringLiteral("d MMM yyyy"));
}

std::vector<HistoryGroup> groupHistory(const std::vector<git::CommitInfo> &commits,
                                       const QDateTime &now) {
    std::vector<HistoryGroup> groups;
    for (const git::CommitInfo &commit : commits) {
        if (groups.empty() || !samePush(groups.back().commits.front(), commit))
            groups.push_back({{}, {}});
        groups.back().commits.push_back(commit);
    }
    for (HistoryGroup &group : groups)
        group.title = titleOf(group.commits, now);
    return groups;
}

std::vector<FileDiff> diffTexts(const doc::Texts &before, const doc::Texts &after, int context) {
    std::set<QString> paths;
    for (const doc::Texts *texts : {&before, &after})
        for (const auto &[path, text] : *texts)
            paths.insert(path);
    std::vector<FileDiff> diffs;
    for (const QString &path : paths) {
        const auto old = before.find(path);
        const auto now = after.find(path);
        const QString a = old == before.end() ? QString() : old->second;
        const QString b = now == after.end() ? QString() : now->second;
        if (a == b && (old == before.end()) == (now == after.end()))
            continue;
        FileDiff diff{path, {}, 0, 0};
        const std::vector<text::DiffLine> all = text::diffLines(a, b);
        for (const text::DiffLine &line : all) {
            diff.added += line.kind == text::DiffLine::Kind::Added ? 1 : 0;
            diff.removed += line.kind == text::DiffLine::Kind::Removed ? 1 : 0;
        }
        diff.lines = text::withContext(all, context);
        diffs.push_back(std::move(diff));
    }
    return diffs;
}

} // namespace peertype::project
