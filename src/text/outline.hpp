#pragma once

#include <QString>

#include <map>
#include <vector>

namespace peertype::text {

// A landmark in a Typst source: a heading, a figure, or a label.
struct OutlineEntry {
    enum class Kind { Heading, Figure, Label };
    Kind kind{Kind::Heading};
    QString path;
    qsizetype position{0}; // UTF-16 offset where the entry's line starts
    int line{0};           // from 1
    int level{1};          // headings: the number of '=', or a #heading call's level
    QString text;
    bool operator==(const OutlineEntry &) const = default;
};

// The headings, figures and labels of one file, in order. Lines inside raw blocks (```) and
// comments are skipped; this is a reading of the source, not of the compiled document.
[[nodiscard]] std::vector<OutlineEntry> outlineOf(const QString &path, const QString &text);

// The outline of several files: the main file first, then the others in path order.
[[nodiscard]] std::vector<OutlineEntry> outlineOf(const std::map<QString, QString> &texts,
                                                  const QString &mainFile);

// The heading a position falls under, or -1: an index into entries.
[[nodiscard]] int sectionAt(const std::vector<OutlineEntry> &entries, const QString &path,
                            qsizetype position);

struct SearchHit {
    QString path;
    qsizetype position{0};
    int line{0};
    QString preview;         // the line, from a little before the match ("…" if cut)
    qsizetype matchStart{0}; // where the match is in the preview
};
// Case-insensitive matches of query in the texts, one per line, at most `limit`: those in the
// file `first` (the one being edited) first, then the others by path.
[[nodiscard]] std::vector<SearchHit> search(const std::map<QString, QString> &texts,
                                            const QString &query, int limit = 200,
                                            const QString &first = {});

} // namespace peertype::text
