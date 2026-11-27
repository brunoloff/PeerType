// ProjectDoc's session metadata: clients, deletion logs and the base commit; and differences.
#include "doc/project_doc.hpp"

#include "doc/project_doc_native.hpp"

#include <QJsonDocument>
#include <QJsonObject>

namespace peertype::doc {
namespace {

QByteArray clientKey(std::uint64_t client) { return QByteArray::number(client); }

std::optional<ClientInfo> parseClient(const QByteArray &json) {
    const QJsonObject object = QJsonDocument::fromJson(json).object();
    const QByteArray device =
        QByteArray::fromHex(object.value(QStringLiteral("device")).toString().toLatin1());
    if (object.isEmpty() || device.isEmpty())
        return std::nullopt;
    return ClientInfo{device, object.value(QStringLiteral("name")).toString(),
                      object.value(QStringLiteral("email")).toString(),
                      static_cast<qint64>(object.value(QStringLiteral("registered")).toDouble())};
}

void putString(const Branch *map, YTransaction *txn, const QByteArray &key,
               const QByteArray &value) {
    YInput input = yinput_string(value.constData());
    ymap_insert(map, txn, key.constData(), &input);
}

QByteArray getString(const Branch *map, const YTransaction *txn, const char *key) {
    const Output value(ymap_get(map, txn, key), youtput_destroy);
    if (!value || value->tag != Y_JSON_STR)
        return {};
    return QByteArray(youtput_read_string(value.get()));
}

} // namespace

void ProjectDoc::registerClient(const ClientInfo &info) {
    const QJsonObject object{{QStringLiteral("device"), QString::fromLatin1(info.device.toHex())},
                             {QStringLiteral("name"), info.name},
                             {QStringLiteral("email"), info.email},
                             {QStringLiteral("registered"), static_cast<double>(info.registered)}};
    const QByteArray json = QJsonDocument(object).toJson(QJsonDocument::Compact);
    const Transaction txn = writeTransaction(native_->doc.get());
    if (getString(native_->clients, txn.get(), clientKey(native_->client).constData()) == json)
        return;
    putString(native_->clients, txn.get(), clientKey(native_->client), json);
}

std::map<std::uint64_t, ClientInfo> ProjectDoc::clients() const {
    std::map<std::uint64_t, ClientInfo> result;
    const Transaction txn = readTransaction(native_->doc.get());
    forEachEntry(native_->clients, txn.get(), [&](const char *key, const YOutput *value) {
        bool ok = false;
        const std::uint64_t client = QByteArray(key).toULongLong(&ok);
        if (!ok || value->tag != Y_JSON_STR)
            return;
        if (auto info = parseClient(QByteArray(youtput_read_string(value))))
            result[client] = std::move(*info);
    });
    return result;
}

void ProjectDoc::logDeletions(const IdSet &deleted) {
    const QByteArray encoded = encodeIdSet(deleted);
    const Transaction txn = writeTransaction(native_->doc.get());
    if (!native_->logEntries) {
        const QByteArray prefix = clientKey(native_->client) + ':';
        int count = 0;
        forEachEntry(native_->deletions, txn.get(), [&](const char *key, const YOutput *) {
            count += QByteArray(key).startsWith(prefix) ? 1 : 0;
        });
        native_->logEntries = count;
    }
    const QByteArray key =
        clientKey(native_->client) + ':' + QByteArray::number(*native_->logEntries);
    YInput input = yinput_binary(encoded.constData(), checkedLength(encoded.size()));
    ymap_insert(native_->deletions, txn.get(), key.constData(), &input);
    ++*native_->logEntries;
}

std::map<std::uint64_t, IdSet> ProjectDoc::deletions() const {
    std::map<std::uint64_t, IdSet> result;
    const Transaction txn = readTransaction(native_->doc.get());
    forEachEntry(native_->deletions, txn.get(), [&](const char *key, const YOutput *value) {
        const QByteArray name(key);
        bool ok = false;
        const std::uint64_t client = name.left(name.indexOf(':')).toULongLong(&ok);
        if (!ok || value->tag != Y_JSON_BUF)
            return;
        const QByteArrayView bytes(youtput_read_binary(value), value->len);
        if (auto set = decodeIdSet(bytes))
            result[client].add(*set);
    });
    return result;
}

void ProjectDoc::setBase(const QByteArray &commit) {
    const Transaction txn = writeTransaction(native_->doc.get());
    if (getString(native_->meta, txn.get(), "base") != commit)
        putString(native_->meta, txn.get(), "base", commit);
}

QByteArray ProjectDoc::base() const {
    const Transaction txn = readTransaction(native_->doc.get());
    return getString(native_->meta, txn.get(), "base");
}

FileChange textDifference(const QString &path, const QString &before, const QString &after) {
    qsizetype start = 0;
    const qsizetype shorter = std::min(before.size(), after.size());
    while (start < shorter && before[start] == after[start])
        ++start;
    qsizetype end = 0;
    while (end < shorter - start &&
           before[before.size() - 1 - end] == after[after.size() - 1 - end])
        ++end;
    // Never split a surrogate pair: move the start back over a high surrogate.
    if (start > 0 && before[start - 1].isHighSurrogate())
        --start;
    if (end > 0 && before[before.size() - end].isLowSurrogate())
        --end;
    return {FileChange::Kind::Edited, path, start, before.size() - start - end,
            after.mid(start, after.size() - start - end)};
}

std::vector<FileChange> differences(const Texts &before, const Texts &after) {
    std::vector<FileChange> changes;
    for (const auto &[path, text] : before) {
        const auto found = after.find(path);
        if (found == after.end())
            changes.push_back({FileChange::Kind::Removed, path, 0, text.size(), {}});
        else if (found->second != text)
            changes.push_back(textDifference(path, text, found->second));
    }
    for (const auto &[path, text] : after)
        if (!before.contains(path))
            changes.push_back({FileChange::Kind::Added, path, 0, 0, text});
    return changes;
}

} // namespace peertype::doc
