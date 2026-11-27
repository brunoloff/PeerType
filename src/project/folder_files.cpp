#include "project/folder_files.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QStringDecoder>

#include <algorithm>

namespace peertype::project {
namespace {

bool validUtf8(const QByteArray &bytes) {
    if (bytes.contains('\0'))
        return false;
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder.decode(bytes); // decoding happens on conversion
    Q_UNUSED(text);
    return !decoder.hasError();
}

} // namespace

bool isTextPath(const QString &path) {
    static const QStringList suffixes{
        QStringLiteral("typ"),  QStringLiteral("bib"),  QStringLiteral("yml"),
        QStringLiteral("yaml"), QStringLiteral("toml"), QStringLiteral("csv"),
        QStringLiteral("tsv"),  QStringLiteral("json"), QStringLiteral("txt"),
        QStringLiteral("xml"),  QStringLiteral("md"),   QStringLiteral("tex"),
        QStringLiteral("sty"),  QStringLiteral("cls"),  QStringLiteral("bst"),
        QStringLiteral("csl"),  QStringLiteral("lua"),  QStringLiteral("gitignore")};
    const qsizetype dot = path.lastIndexOf(QLatin1Char('.'));
    return dot >= 0 && suffixes.contains(path.mid(dot + 1).toLower());
}

bool isTypstSource(const QString &path) { return path.endsWith(QStringLiteral(".typ")); }

bool isProjectPath(const QString &path) {
    if (path.isEmpty() || path.startsWith(QLatin1Char('/')) || path.contains(QLatin1Char('\\')))
        return false;
    const QStringList parts = path.split(QLatin1Char('/'));
    return std::none_of(parts.begin(), parts.end(), [](const QString &part) {
        return part.isEmpty() || part == QStringLiteral(".") || part == QStringLiteral("..");
    });
}

bool isHiddenPath(const QString &path) {
    const QStringList parts = path.split(QLatin1Char('/'));
    return std::any_of(parts.begin(), parts.end(),
                       [](const QString &part) { return part.startsWith(QLatin1Char('.')); });
}

FolderFiles classify(const Binaries &files) {
    FolderFiles result;
    for (const auto &[path, bytes] : files) {
        if (isTextPath(path) && bytes.size() <= maxTextBytes && validUtf8(bytes))
            result.texts[path] = QString::fromUtf8(bytes);
        else
            result.binaries[path] = bytes;
    }
    return result;
}

Binaries readFolder(const QString &folder) {
    Binaries files;
    const QDir root(folder);
    // Hidden entries are skipped by the filter, so .git and its contents are never visited.
    QDirIterator iterator(folder, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString full = iterator.next();
        const QString path = root.relativeFilePath(full);
        QFile file(full);
        if (!isProjectPath(path) || iterator.fileInfo().size() > maxBinaryBytes ||
            !file.open(QIODevice::ReadOnly))
            continue;
        files[path] = file.readAll();
    }
    return files;
}

} // namespace peertype::project
