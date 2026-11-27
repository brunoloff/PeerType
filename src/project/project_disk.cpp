// Project: following changes other programs make to the folder's text files.
#include "git/git.hpp"
#include "project/project.hpp"

#include <QDir>
#include <QFile>

namespace peertype::project {

void Project::watchFiles() {
    if (!watcher_.files().isEmpty())
        watcher_.removePaths(watcher_.files());
    const QDir root(folder_);
    QStringList files;
    for (const auto &[path, text] : onDisk_)
        files << root.filePath(path);
    if (!files.isEmpty())
        watcher_.addPaths(files);
}

// Each changed file is merged three ways: what the folder had, what the session has now, and
// what the other program wrote. The result is this device's edit.
void Project::readChangedFiles() {
    const QDir root(folder_);
    QStringList files = changedOnDisk_;
    files.removeDuplicates();
    changedOnDisk_.clear();
    for (const QString &file : files) {
        const QString path = root.relativeFilePath(file);
        QFile read(file);
        const auto known = onDisk_.find(path);
        const std::optional<QString> current = doc_->text(path);
        if (known == onDisk_.end() || !current || !read.open(QIODevice::ReadOnly))
            continue; // deleted files are left to the session; it may write them again
        const QString disk = QString::fromUtf8(read.readAll());
        if (disk == known->second)
            continue; // our own save, or no change
        const QString merged =
            *current == known->second
                ? disk
                : git::mergeTexts(known->second, *current, disk, QStringLiteral("session"),
                                  QStringLiteral("disk"))
                      .text;
        known->second = disk;
        const doc::FileChange change = doc::textDifference(path, *current, merged);
        if (!doc_->edit(path, change.position, change.removed, change.inserted))
            continue;
        changed({change}, true, false, mePerson_);
    }
    watchFiles();
}

} // namespace peertype::project
