#pragma once

#include <QString>

#include <vector>

namespace peertype::text {

// An entry of a BibTeX file, for the citation card's search: its key and the fields shown.
struct BibEntry {
    QString key;
    QString type; // "article", "book", ...
    QString title;
    QString author;
    QString year;
    bool operator==(const BibEntry &) const = default;
};

// The entries of a BibTeX text, in order. Field values lose their outer braces or quotes and
// their inner braces; @string, @preamble and @comment are skipped, and so is anything that is
// not an entry. A reading for searching, not a full BibTeX parser.
[[nodiscard]] std::vector<BibEntry> bibEntries(const QString &text);

} // namespace peertype::text
