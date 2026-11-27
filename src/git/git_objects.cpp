// Repository's object plumbing: reading trees and blobs, writing them, and committing.
#include "git/git.hpp"

namespace peertype::git {
namespace {

QString objectType(const QString &mode) {
    if (mode == QStringLiteral("040000"))
        return QStringLiteral("tree");
    if (mode == QStringLiteral("160000"))
        return QStringLiteral("commit"); // a submodule, kept as it is
    return QStringLiteral("blob");
}

// Files by directory: the entries directly in it, and its subdirectories.
struct Directory {
    std::map<QString, TreeFile> files;
    std::map<QString, Directory> directories;
};

Directory nest(const TreeFiles &files) {
    Directory root;
    for (const auto &[path, file] : files) {
        const QStringList parts = path.split(QLatin1Char('/'));
        Directory *directory = &root;
        for (qsizetype i = 0; i + 1 < parts.size(); ++i)
            directory = &directory->directories[parts[i]];
        directory->files[parts.last()] = file;
    }
    return root;
}

QByteArray writeDirectory(const Repository &repository, const Directory &directory) {
    QByteArray input;
    const auto entry = [&input](const QString &mode, const QByteArray &id, const QString &name) {
        input += mode.toLatin1() + ' ' + objectType(mode).toLatin1() + ' ' + id + '\t' +
                 name.toUtf8() + '\0';
    };
    for (const auto &[name, child] : directory.directories)
        entry(QStringLiteral("040000"), writeDirectory(repository, child), name);
    for (const auto &[name, file] : directory.files)
        entry(file.mode, file.blob, name);
    return repository.run({QStringLiteral("mktree"), QStringLiteral("-z")}, input).out.trimmed();
}

} // namespace

TreeFiles Repository::files(const QByteArray &commit, const QString &prefix, bool sizes) const {
    QStringList arguments{QStringLiteral("ls-tree"), QStringLiteral("-r"), QStringLiteral("-z"),
                          QStringLiteral("--full-tree"), QString::fromLatin1(commit)};
    if (sizes)
        arguments.insert(1, QStringLiteral("--long"));
    const QString folder = prefix.isEmpty() ? QString() : prefix + QLatin1Char('/');
    if (!prefix.isEmpty())
        arguments << QStringLiteral("--") << prefix;
    TreeFiles files;
    const QByteArray out = run(arguments).out;
    for (const QByteArray &line : out.split('\0')) {
        const qsizetype tab = line.indexOf('\t');
        // "mode type id[ size]": the size is padded with spaces.
        const QList<QByteArray> fields = line.left(tab).simplified().split(' ');
        if (tab < 0 || fields.size() != (sizes ? 4 : 3))
            continue;
        const QString path = QString::fromUtf8(line.mid(tab + 1));
        if (path.startsWith(folder))
            files[path.mid(folder.size())] = {QString::fromLatin1(fields[0]), fields[2],
                                              sizes ? fields[3].toLongLong() : -1};
    }
    return files;
}

std::map<QByteArray, QByteArray> Repository::blobs(const std::vector<QByteArray> &ids) const {
    std::map<QByteArray, QByteArray> contents;
    if (ids.empty())
        return contents;
    QByteArray input;
    for (const QByteArray &id : ids)
        input += id + '\n';
    const QByteArray out = run({QStringLiteral("cat-file"), QStringLiteral("--batch")}, input).out;
    qsizetype position = 0;
    while (position < out.size()) {
        const qsizetype newline = out.indexOf('\n', position);
        const QList<QByteArray> header = out.mid(position, newline - position).split(' ');
        if (newline < 0 || header.size() != 3)
            throw GitError(QStringLiteral("git cat-file --batch"), 0,
                           QString::fromUtf8(out.mid(position, 80)));
        const qsizetype size = header[2].toLongLong();
        contents[header[0]] = out.mid(newline + 1, size);
        position = newline + 1 + size + 1; // the content is followed by a newline
    }
    return contents;
}

QByteArray Repository::writeBlob(const QByteArray &content) const {
    return run({QStringLiteral("hash-object"), QStringLiteral("-w"), QStringLiteral("--stdin")},
               content)
        .out.trimmed();
}

QByteArray Repository::writeTree(const TreeFiles &files) const {
    return writeDirectory(*this, nest(files));
}

QByteArray Repository::replaceSubtree(const QByteArray &commit, const QString &prefix,
                                      const TreeFiles &files) const {
    TreeFiles all = commit.isEmpty() ? TreeFiles() : this->files(commit);
    const QString folder = prefix.isEmpty() ? QString() : prefix + QLatin1Char('/');
    std::erase_if(all, [&folder](const auto &entry) { return entry.first.startsWith(folder); });
    for (const auto &[path, file] : files)
        all[folder + path] = file;
    return writeTree(all);
}

QByteArray Repository::commit(const CommitSpec &spec) const {
    QStringList arguments{QStringLiteral("commit-tree"), QString::fromLatin1(spec.tree)};
    for (const QByteArray &parent : spec.parents)
        arguments << QStringLiteral("-p") << QString::fromLatin1(parent);
    arguments << QStringLiteral("-F") << QStringLiteral("-");
    QProcessEnvironment people;
    people.insert(QStringLiteral("GIT_AUTHOR_NAME"), spec.author.name);
    people.insert(QStringLiteral("GIT_AUTHOR_EMAIL"), spec.author.email);
    people.insert(QStringLiteral("GIT_COMMITTER_NAME"), spec.committer.name);
    people.insert(QStringLiteral("GIT_COMMITTER_EMAIL"), spec.committer.email);
    return run(arguments, spec.message.toUtf8(), {0}, people).out.trimmed();
}

} // namespace peertype::git
