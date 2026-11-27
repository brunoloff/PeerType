#pragma once

// The Yrs side of ProjectDoc, shared by its source files.
#include "doc/project_doc.hpp"
#include "doc/yrs_native.hpp"

namespace peertype::doc {

struct ProjectDoc::Native {
    static constexpr const char *filesName = "files";         // path -> Y.Text
    static constexpr const char *clientsName = "clients";     // client id -> JSON ClientInfo
    static constexpr const char *deletionsName = "deletions"; // "client:n" -> encoded IdSet
    static constexpr const char *metaName = "meta";           // "base" -> commit

    explicit Native(std::uint64_t id);
    Native(const Native &) = delete;
    Native &operator=(const Native &) = delete;

    // The Y.Text of a file, or nullptr.
    [[nodiscard]] const Branch *fileText(const YTransaction *txn, const QString &path) const {
        const Output value(ymap_get(files, txn, path.toUtf8().constData()), youtput_destroy);
        return value && value->tag == Y_TEXT ? youtput_read_ytext(value.get()) : nullptr;
    }

    DocPtr doc;
    std::uint64_t client;
    Branch *files{nullptr};
    Branch *clients{nullptr};
    Branch *deletions{nullptr};
    Branch *meta{nullptr};
    // While a local transaction commits, what it deleted is gathered here.
    bool local{false};
    IdSet pendingDeleted;
    // How many deletion log entries this client has written, once counted.
    std::optional<int> logEntries;
};

// Calls visit(key, value) for every entry of a map.
template <typename Visit>
void forEachEntry(const Branch *map, const YTransaction *txn, Visit &&visit) {
    YMapIter *iterator = ymap_iter(map, txn);
    while (YMapEntry *entry = ymap_iter_next(iterator)) {
        visit(entry->key, entry->value);
        ymap_entry_destroy(entry);
    }
    ymap_iter_destroy(iterator);
}

// Whether [position, position + length) lies in text without splitting a surrogate pair.
[[nodiscard]] inline bool validRange(const QString &text, qsizetype position, qsizetype length) {
    if (position < 0 || length < 0 || position > text.size() || length > text.size() - position)
        return false;
    const auto splits = [&text](qsizetype at) {
        return at > 0 && at < text.size() && text[at - 1].isHighSurrogate() &&
               text[at].isLowSurrogate();
    };
    return !splits(position) && !splits(position + length);
}

} // namespace peertype::doc
