#include "project/file_tree.hpp"

#include <algorithm>
#include <set>

namespace peertype::project {
namespace {

QString parentOf(const QString &path) {
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? QString() : path.left(slash);
}

QString nameOf(const QString &path) { return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1); }

bool byName(const QString &a, const QString &b) {
    const int order = QString::compare(nameOf(a), nameOf(b), Qt::CaseInsensitive);
    return order != 0 ? order < 0 : a < b;
}

// Every folder: those given, and those the files are in, with all their parents.
std::set<QString> allFolders(const QStringList &files, const QStringList &folders) {
    std::set<QString> all;
    const auto add = [&all](QString folder) {
        while (!folder.isEmpty() && all.insert(folder).second)
            folder = parentOf(folder);
    };
    for (const QString &file : files)
        add(parentOf(file));
    for (const QString &folder : folders)
        add(folder);
    return all;
}

struct Builder {
    const QStringList &files;
    const std::set<QString> &folders;
    const QSet<QString> &collapsed;
    std::vector<TreeRow> rows;

    void add(const QString &parent, int depth) {
        QStringList subfolders;
        for (const QString &folder : folders)
            if (parentOf(folder) == parent)
                subfolders.append(folder);
        QStringList here;
        for (const QString &file : files)
            if (parentOf(file) == parent)
                here.append(file);
        std::sort(subfolders.begin(), subfolders.end(), byName);
        std::sort(here.begin(), here.end(), byName);
        for (const QString &folder : subfolders) {
            const bool open = !collapsed.contains(folder);
            rows.push_back({folder, nameOf(folder), depth, true, open});
            if (open)
                add(folder, depth + 1);
        }
        for (const QString &file : here)
            rows.push_back({file, nameOf(file), depth, false, true});
    }
};

} // namespace

std::vector<TreeRow> fileTree(const QStringList &files, const QStringList &folders,
                              const QSet<QString> &collapsed) {
    const std::set<QString> all = allFolders(files, folders);
    Builder builder{files, all, collapsed, {}};
    builder.add(QString(), 0);
    return builder.rows;
}

} // namespace peertype::project
