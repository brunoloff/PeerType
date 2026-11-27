#pragma once

// The Yrs C interface and small owners for what it hands out, shared by doc/'s sources.
extern "C" {
#include <libyrs.h>
}

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

#include <memory>
#include <stdexcept>
#include <string>

namespace peertype::doc {

using DocPtr = std::unique_ptr<YDoc, decltype(&ydoc_destroy)>;
using Transaction = std::unique_ptr<YTransaction, decltype(&ytransaction_commit)>;
using Output = std::unique_ptr<YOutput, decltype(&youtput_destroy)>;

// Every document keeps deleted content (to render earlier states) and counts in UTF-16.
[[nodiscard]] inline DocPtr newDoc(std::uint64_t client) {
    YOptions options{};
    options.id = client;
    options.flags = Y_OFFSET_UTF16 | Y_SKIP_GC;
    DocPtr doc(ydoc_new_with_options(options), ydoc_destroy);
    if (!doc)
        throw std::runtime_error("Yrs could not create a document");
    return doc;
}

[[nodiscard]] inline Transaction readTransaction(YDoc *doc) {
    Transaction txn(ydoc_read_transaction(doc), ytransaction_commit);
    if (!txn)
        throw std::runtime_error("Yrs read transaction could not start");
    return txn;
}

[[nodiscard]] inline Transaction writeTransaction(YDoc *doc) {
    Transaction txn(ydoc_write_transaction(doc, 0, nullptr), ytransaction_commit);
    if (!txn)
        throw std::runtime_error("Yrs write transaction could not start");
    return txn;
}

// Takes a binary Yrs allocated, freeing it. Call the Yrs function first: the length it sets
// must not be read in the same expression.
[[nodiscard]] inline QByteArray takeBinary(char *data, std::uint32_t length) {
    if (data == nullptr)
        return {};
    QByteArray bytes(data, static_cast<qsizetype>(length));
    ybinary_destroy(data, length);
    return bytes;
}

// Takes a string Yrs allocated, freeing it.
[[nodiscard]] inline QString takeString(char *text) {
    if (text == nullptr)
        return {};
    QString value = QString::fromUtf8(text);
    ystring_destroy(text);
    return value;
}

[[nodiscard]] inline std::uint32_t checkedLength(qsizetype length) {
    if (length < 0 || length > static_cast<qsizetype>(UINT32_MAX))
        throw std::length_error("more than Yrs can take at once");
    return static_cast<std::uint32_t>(length);
}

} // namespace peertype::doc
