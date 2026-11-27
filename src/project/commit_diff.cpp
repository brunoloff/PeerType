#include "project/commit_diff.hpp"

#include "project/folder_files.hpp"

#include <set>

namespace peertype::project {
namespace {

// A text file's lines; anything else (or a text too large or not UTF-8) has none.
std::optional<QString> textOf(const QString &path, const QByteArray *bytes) {
    if (bytes == nullptr || !isTextPath(path))
        return std::nullopt;
    const FolderFiles files = classify({{path, *bytes}});
    const auto found = files.texts.find(path);
    return found == files.texts.end() ? std::nullopt : std::optional(found->second);
}

FileDiff lineDiff(const QString &path, const QString &before, const QString &after, int context) {
    FileDiff diff{path, {}, 0, 0, FileDiff::Change::Modified, -1};
    const std::vector<text::DiffLine> all = text::diffLines(before, after);
    for (const text::DiffLine &line : all) {
        diff.added += line.kind == text::DiffLine::Kind::Added ? 1 : 0;
        diff.removed += line.kind == text::DiffLine::Kind::Removed ? 1 : 0;
    }
    diff.lines = text::withContext(all, context);
    return diff;
}

// A file only on one side: added or removed, by its size.
FileDiff bySize(const QString &path, FileDiff::Change change, const git::TreeFile &file) {
    return {path, {}, 0, 0, change, file.size};
}

// The ids of the text files changed between the trees, both sides: the only ones read.
std::vector<QByteArray> changedTexts(const git::TreeFiles &old, const git::TreeFiles &now) {
    std::vector<QByteArray> ids;
    for (const auto &[path, file] : now) {
        const auto was = old.find(path);
        if (was != old.end() && was->second.blob != file.blob && isTextPath(path))
            ids.insert(ids.end(), {was->second.blob, file.blob});
    }
    return ids;
}

} // namespace

std::vector<FileDiff> commitDiff(const git::Repository &repository, const QString &prefix,
                                 const QByteArray &before, const QByteArray &after, int context) {
    const git::TreeFiles old =
        before.isEmpty() ? git::TreeFiles() : repository.files(before, prefix, true);
    const git::TreeFiles now = repository.files(after, prefix, true);
    const std::map<QByteArray, QByteArray> contents = repository.blobs(changedTexts(old, now));
    const auto bytesOf = [&contents](const git::TreeFile &file) -> const QByteArray * {
        const auto found = contents.find(file.blob);
        return found == contents.end() ? nullptr : &found->second;
    };
    std::set<QString> paths;
    for (const git::TreeFiles *files : {&old, &now})
        for (const auto &[path, file] : *files)
            paths.insert(path);
    std::vector<FileDiff> diffs;
    for (const QString &path : paths) {
        const auto a = old.find(path), b = now.find(path);
        if (a == old.end())
            diffs.push_back(bySize(path, FileDiff::Change::Added, b->second));
        else if (b == now.end())
            diffs.push_back(bySize(path, FileDiff::Change::Removed, a->second));
        else if (a->second.blob != b->second.blob) {
            const auto was = textOf(path, bytesOf(a->second));
            const auto is = textOf(path, bytesOf(b->second));
            diffs.push_back(was && is ? lineDiff(path, *was, *is, context)
                                      : bySize(path, FileDiff::Change::Modified, b->second));
        }
    }
    return diffs;
}

} // namespace peertype::project
