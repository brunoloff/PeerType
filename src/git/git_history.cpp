// Repository's history: log, blame, counting, remotes and cloning.
#include "git/git.hpp"

#include <QDir>
#include <QFileInfo>

namespace peertype::git {
namespace {

constexpr char recordSeparator = '\x1e';
constexpr char fieldSeparator = '\x1f';

std::optional<CommitInfo> parseHeader(const QByteArray &line) {
    const QList<QByteArray> f = line.split(fieldSeparator);
    if (f.size() != 10)
        return std::nullopt;
    CommitInfo commit;
    commit.hash = f[0];
    for (const QByteArray &parent : f[1].split(' '))
        if (!parent.isEmpty())
            commit.parents.push_back(parent);
    commit.author = {QString::fromUtf8(f[2]), QString::fromUtf8(f[3])};
    commit.committer = {QString::fromUtf8(f[4]), QString::fromUtf8(f[5])};
    commit.authorTime = f[6].toLongLong();
    commit.commitTime = f[7].toLongLong();
    commit.subject = QString::fromUtf8(f[8]);
    // The app was called PeerTex before: its commits count too.
    const QByteArray via = f[9].trimmed();
    commit.viaPeerType = via == "PeerType" || via == "PeerTex";
    return commit;
}

void addNumstat(CommitInfo &commit, const QByteArray &line) {
    const QList<QByteArray> f = line.split('\t');
    if (f.size() < 3)
        return;
    commit.added += f[0].toInt(); // "-" for binary files counts as 0
    commit.removed += f[1].toInt();
    commit.files << QString::fromUtf8(f[2]);
}

} // namespace

std::vector<CommitInfo> Repository::log(const QString &revision, int max,
                                        const QString &path) const {
    QStringList arguments{
        QStringLiteral("log"),
        QStringLiteral("-n"),
        QString::number(max),
        QStringLiteral("--numstat"),
        QStringLiteral("--format=%x1e%H%x1f%P%x1f%an%x1f%ae%x1f%cn%x1f%ce%x1f%at%x1f%ct%x1f%s%x1f%("
                       "trailers:key=Pushed-with,valueonly,separator=%x2c)"),
        revision};
    if (!path.isEmpty())
        arguments << QStringLiteral("--") << path;
    const RunResult result = run(arguments, {}, {0, 128});
    std::vector<CommitInfo> commits;
    if (result.exitCode != 0)
        return commits; // no commits yet
    for (const QByteArray &record : result.out.split(recordSeparator)) {
        const QList<QByteArray> lines = record.split('\n');
        if (lines.isEmpty())
            continue;
        std::optional<CommitInfo> commit = parseHeader(lines.first());
        if (!commit)
            continue;
        for (qsizetype i = 1; i < lines.size(); ++i)
            addNumstat(*commit, lines[i]);
        commits.push_back(std::move(*commit));
    }
    return commits;
}

std::vector<Signature> Repository::blame(const QByteArray &commit, const QString &path) const {
    const RunResult result = run({QStringLiteral("blame"), QStringLiteral("--line-porcelain"),
                                  QString::fromLatin1(commit), QStringLiteral("--"), path},
                                 {}, {0, 128});
    std::vector<Signature> lines;
    if (result.exitCode != 0)
        return lines;
    Signature current;
    for (const QByteArray &line : result.out.split('\n')) {
        if (line.startsWith("author "))
            current.name = QString::fromUtf8(line.mid(7));
        else if (line.startsWith("author-mail "))
            current.email =
                QString::fromUtf8(line.mid(12)).remove(QLatin1Char('<')).remove(QLatin1Char('>'));
        else if (line.startsWith('\t'))
            lines.push_back(current); // the line's content ends each record
    }
    return lines;
}

int Repository::countAhead(const QByteArray &from, const QByteArray &to) const {
    const RunResult result = run({QStringLiteral("rev-list"), QStringLiteral("--count"),
                                  QString::fromLatin1(from + ".." + to)},
                                 {}, {0, 128});
    return result.exitCode == 0 ? result.out.trimmed().toInt() : -1;
}

std::optional<QString> Repository::remoteUrl(const QString &remote) const {
    const RunResult result =
        run({QStringLiteral("remote"), QStringLiteral("get-url"), remote}, {}, {0, 2, 128});
    if (result.exitCode != 0)
        return std::nullopt;
    return QString::fromUtf8(result.out.trimmed());
}

Repository Repository::clone(const QString &url, const QString &folder) {
    const QString parent = QFileInfo(folder).absolutePath();
    QDir().mkpath(parent);
    Repository(parent).run({QStringLiteral("clone"), QStringLiteral("--quiet"), url, folder});
    return Repository(QDir(folder).absolutePath());
}

} // namespace peertype::git
