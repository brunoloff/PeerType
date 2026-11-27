#pragma once

#include "doc/project_doc.hpp"

#include <QByteArray>
#include <QString>

#include <map>

namespace peertype::project {

// Files that are not edited as text: images, fonts, PDFs, data in binary formats.
using Binaries = std::map<QString, QByteArray>;

struct FolderFiles {
    doc::Texts texts;
    Binaries binaries;
};

// Whether a file is edited as text, judging by its name: Typst sources and the text formats
// Typst reads (bibliographies, data). Others are binary.
[[nodiscard]] bool isTextPath(const QString &path);
// Whether a file goes to Typst as source (incrementally reparsed) rather than as bytes.
[[nodiscard]] bool isTypstSource(const QString &path);
// A project path is relative, with forward slashes, and no empty, "." or ".." parts.
[[nodiscard]] bool isProjectPath(const QString &path);
// Whether a path is hidden (a part of it starts with "."): such files (.gitignore, .github/)
// are not the project's, in the folder or in a commit, so commits keep them as they are.
[[nodiscard]] bool isHiddenPath(const QString &path);

// Splits files into texts and binaries. A text-named file that is not valid UTF-8, contains
// NUL or is over the size limit is treated as binary.
[[nodiscard]] FolderFiles classify(const Binaries &files);

// The files in a folder, skipping hidden files and folders (such as .git) and anything over
// the size limit for binaries.
[[nodiscard]] Binaries readFolder(const QString &folder);

inline constexpr qsizetype maxTextBytes = 4 * 1024 * 1024;
inline constexpr qsizetype maxBinaryBytes = 64 * 1024 * 1024;

} // namespace peertype::project
