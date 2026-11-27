#include "git/git.hpp"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

#include <algorithm>

namespace peertype::git {
namespace {

constexpr int timeoutMs = 120'000;

QString describe(const QStringList &arguments) {
    return QStringLiteral("git ") + arguments.join(QLatin1Char(' '));
}

RunResult runGit(const QString &directory, const QStringList &arguments, const QByteArray &input,
                 const QProcessEnvironment &extra) {
    QProcess process;
    process.setWorkingDirectory(directory);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    for (const QString &key : extra.keys())
        environment.insert(key, extra.value(key));
    process.setProcessEnvironment(environment);
    process.start(QStringLiteral("git"), arguments);
    if (!process.waitForStarted(timeoutMs))
        throw GitError(describe(arguments), -1, QStringLiteral("git could not be started"));
    if (!input.isEmpty())
        process.write(input);
    process.closeWriteChannel();
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished();
        throw GitError(describe(arguments), -1, QStringLiteral("git took too long"));
    }
    const int code = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    return {code, process.readAllStandardOutput(), process.readAllStandardError()};
}

} // namespace

GitError::GitError(const QString &command, int exitCode, const QString &output)
    : std::runtime_error((command + QStringLiteral(" failed (") + QString::number(exitCode) +
                          QStringLiteral("): ") + output.trimmed())
                             .toStdString()),
      exitCode_(exitCode), output_(output) {}

Repository::Repository(QString root) : root_(std::move(root)) {}

std::optional<Repository> Repository::find(const QString &folder) {
    try {
        const RunResult result = runGit(
            folder, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")}, {}, {});
        if (result.exitCode != 0)
            return std::nullopt;
        return Repository(QDir::cleanPath(QString::fromUtf8(result.out.trimmed())));
    } catch (const GitError &) {
        return std::nullopt; // no git program
    }
}

RunResult Repository::run(const QStringList &arguments, const QByteArray &input,
                          const std::vector<int> &ok, const QProcessEnvironment &extra) const {
    RunResult result = runGit(root_, arguments, input, extra);
    if (std::find(ok.begin(), ok.end(), result.exitCode) == ok.end())
        throw GitError(describe(arguments), result.exitCode,
                       QString::fromUtf8(result.err + result.out));
    return result;
}

std::optional<QByteArray> Repository::resolve(const QString &revision) const {
    const RunResult result =
        run({QStringLiteral("rev-parse"), QStringLiteral("--verify"), QStringLiteral("--quiet"),
             revision + QStringLiteral("^{commit}")},
            {}, {0, 1});
    if (result.exitCode != 0)
        return std::nullopt;
    return result.out.trimmed();
}

std::optional<QString> Repository::currentBranch() const {
    const RunResult result = run({QStringLiteral("symbolic-ref"), QStringLiteral("--quiet"),
                                  QStringLiteral("--short"), QStringLiteral("HEAD")},
                                 {}, {0, 1});
    if (result.exitCode != 0)
        return std::nullopt;
    return QString::fromUtf8(result.out.trimmed());
}

std::optional<QString> Repository::config(const QString &key) const {
    const RunResult result =
        run({QStringLiteral("config"), QStringLiteral("--get"), key}, {}, {0, 1});
    if (result.exitCode != 0)
        return std::nullopt;
    return QString::fromUtf8(result.out.trimmed());
}

bool Repository::hasRemote(const QString &remote) const {
    const RunResult result = run({QStringLiteral("remote")});
    return QString::fromUtf8(result.out).split(QLatin1Char('\n')).contains(remote);
}

Signature Repository::user() const {
    return {config(QStringLiteral("user.name")).value_or(qEnvironmentVariable("USER")),
            config(QStringLiteral("user.email")).value_or(QString())};
}

std::optional<QByteArray> Repository::mergeBase(const QByteArray &a, const QByteArray &b) const {
    const RunResult result = run(
        {QStringLiteral("merge-base"), QString::fromLatin1(a), QString::fromLatin1(b)}, {}, {0, 1});
    if (result.exitCode != 0)
        return std::nullopt;
    return result.out.trimmed();
}

bool Repository::isAncestor(const QByteArray &ancestor, const QByteArray &descendant) const {
    return run({QStringLiteral("merge-base"), QStringLiteral("--is-ancestor"),
                QString::fromLatin1(ancestor), QString::fromLatin1(descendant)},
               {}, {0, 1})
               .exitCode == 0;
}

bool Repository::updateRef(const QString &ref, const QByteArray &target,
                           const QByteArray &expected) const {
    QStringList arguments{QStringLiteral("update-ref"), QStringLiteral("-m"),
                          QStringLiteral("PeerType"), ref, QString::fromLatin1(target)};
    if (!expected.isEmpty())
        arguments << QString::fromLatin1(expected);
    return run(arguments, {}, {0, 1, 128}).exitCode == 0;
}

void Repository::deleteRef(const QString &ref) const {
    run({QStringLiteral("update-ref"), QStringLiteral("-d"), ref});
}

bool Repository::fetch(const QString &remote, const QString &branch, const QString &into) const {
    const RunResult result =
        run({QStringLiteral("fetch"), QStringLiteral("--quiet"), remote,
             QStringLiteral("+refs/heads/") + branch + QLatin1Char(':') + into},
            {}, {0, 1, 128});
    if (result.exitCode == 0)
        return true;
    if (result.err.contains("couldn't find remote ref"))
        return false;
    throw GitError(QStringLiteral("git fetch ") + remote, result.exitCode,
                   QString::fromUtf8(result.err));
}

PushResult Repository::push(const QString &remote, const QString &localRef,
                            const QString &branch) const {
    const RunResult result =
        run({QStringLiteral("push"), QStringLiteral("--quiet"), QStringLiteral("--porcelain"),
             remote, localRef + QStringLiteral(":refs/heads/") + branch},
            {}, {0, 1});
    if (result.exitCode == 0)
        return PushResult::Pushed;
    // "[rejected]" is the remote having moved on; anything else (such as branch protection,
    // "[remote rejected]") will not get better by retrying.
    if (result.out.contains("[rejected]"))
        return PushResult::Rejected;
    throw GitError(QStringLiteral("git push ") + remote, result.exitCode,
                   QString::fromUtf8(result.err + result.out));
}

MergeOutcome mergeTexts(const QString &base, const QString &ours, const QString &theirs,
                        const QString &oursLabel, const QString &theirsLabel) {
    QTemporaryDir directory;
    if (!directory.isValid())
        throw GitError(QStringLiteral("git merge-file"), -1, QStringLiteral("no temporary folder"));
    const auto write = [&](const char *name, const QString &text) {
        QFile file(directory.filePath(QString::fromLatin1(name)));
        if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0)
            throw GitError(QStringLiteral("git merge-file"), -1, file.errorString());
        return file.fileName();
    };
    const QStringList arguments{
        QStringLiteral("merge-file"), QStringLiteral("-p"),   QStringLiteral("-L"),   oursLabel,
        QStringLiteral("-L"),         QStringLiteral("base"), QStringLiteral("-L"),   theirsLabel,
        write("ours", ours),          write("base", base),    write("theirs", theirs)};
    const RunResult result = runGit(directory.path(), arguments, {}, {});
    // Exit status: 0 clean, the number of conflicts (capped at 127) otherwise, negative on error.
    if (result.exitCode < 0 || result.exitCode > 127)
        throw GitError(describe(arguments), result.exitCode, QString::fromUtf8(result.err));
    return {QString::fromUtf8(result.out), result.exitCode > 0};
}

} // namespace peertype::git
