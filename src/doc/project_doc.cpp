#include "doc/project_doc.hpp"

#include "doc/project_doc_native.hpp"

#include <QCryptographicHash>
#include <QRandomGenerator>

namespace peertype::doc {
namespace {

constexpr std::uint64_t clientMask = (std::uint64_t{1} << 53) - 1; // Yjs ids fit in a double

std::uint64_t randomClient() {
    std::uint64_t client = 0;
    while (client == 0)
        client = QRandomGenerator::system()->generate64() & clientMask;
    return client;
}

void observeDeletions(void *state, YAfterTransactionEvent *event) {
    auto *native = static_cast<ProjectDoc::Native *>(state);
    if (!native->local)
        return;
    const YIdSet &set = event->delete_set;
    for (std::uint32_t i = 0; i < set.entries_count; ++i)
        for (std::uint32_t r = 0; r < set.ranges[i].len; ++r)
            native->pendingDeleted.add(set.client_ids[i],
                                       {set.ranges[i].seq[r].start, set.ranges[i].seq[r].end});
}

// Inserts a whole text file into the files map.
void insertFile(const Branch *files, YTransaction *txn, const QString &path, const QString &text) {
    QByteArray utf8 = text.toUtf8();
    YInput input = yinput_ytext(utf8.data());
    ymap_insert(files, txn, path.toUtf8().constData(), &input);
}

} // namespace

ProjectDoc::Native::Native(std::uint64_t id) : doc(newDoc(id)), client(id) {
    files = ymap(doc.get(), filesName);
    clients = ymap(doc.get(), clientsName);
    deletions = ymap(doc.get(), deletionsName);
    meta = ymap(doc.get(), metaName);
    const Transaction txn = writeTransaction(doc.get());
    ytransaction_observe_after_transaction(txn.get(), 9, "deletions", this, observeDeletions);
}

ProjectDoc::ProjectDoc(std::uint64_t client)
    : native_(std::make_unique<Native>(client == 0 ? randomClient() : client & clientMask)) {}

ProjectDoc::~ProjectDoc() = default;

std::uint64_t ProjectDoc::seedClient(QByteArrayView commit) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArrayView("peertype seed "));
    hash.addData(commit);
    const QByteArray digest = hash.result();
    std::uint64_t client = 0;
    for (int i = 0; i < 8; ++i)
        client = (client << 8) | static_cast<std::uint8_t>(digest[i]);
    client &= clientMask;
    return client == 0 ? 1 : client;
}

QByteArray ProjectDoc::seedUpdate(QByteArrayView commit, const Texts &files) {
    const DocPtr doc = newDoc(seedClient(commit));
    const Branch *map = ymap(doc.get(), Native::filesName);
    {
        const Transaction txn = writeTransaction(doc.get());
        for (const auto &[path, text] : files) // std::map: in path order, so the same everywhere
            insertFile(map, txn.get(), path, text);
    }
    const Transaction txn = readTransaction(doc.get());
    std::uint32_t length = 0;
    char *data = ytransaction_state_diff_v1(txn.get(), nullptr, 0, &length);
    return takeBinary(data, length);
}

std::uint64_t ProjectDoc::client() const { return native_->client; }

std::optional<std::vector<FileChange>> ProjectDoc::apply(QByteArrayView update) {
    const Texts before = texts();
    std::uint8_t error = 0;
    {
        const Transaction txn = writeTransaction(native_->doc.get());
        error = ytransaction_apply(txn.get(), update.data(), checkedLength(update.size()));
    }
    if (error != 0)
        return std::nullopt;
    return differences(before, texts());
}

QByteArray ProjectDoc::stateVector() const {
    const Transaction txn = readTransaction(native_->doc.get());
    std::uint32_t length = 0;
    char *data = ytransaction_state_vector_v1(txn.get(), &length);
    return takeBinary(data, length);
}

QByteArray ProjectDoc::update(QByteArrayView stateVector) const {
    const Transaction txn = readTransaction(native_->doc.get());
    std::uint32_t length = 0;
    char *data =
        ytransaction_state_diff_v1(txn.get(), stateVector.empty() ? nullptr : stateVector.data(),
                                   checkedLength(stateVector.size()), &length);
    return takeBinary(data, length);
}

Snapshot ProjectDoc::snapshot() const {
    const Transaction txn = readTransaction(native_->doc.get());
    std::uint32_t length = 0;
    char *data = ytransaction_snapshot(txn.get(), &length);
    const QByteArray bytes = takeBinary(data, length);
    auto decoded = decodeSnapshot(bytes);
    if (!decoded)
        throw std::runtime_error("Yrs gave a snapshot PeerType cannot read");
    return std::move(*decoded);
}

QByteArray ProjectDoc::updateAt(const Snapshot &snapshot) const {
    const QByteArray bytes = encodeSnapshot(snapshot);
    const Transaction txn = readTransaction(native_->doc.get());
    std::uint32_t length = 0;
    char *data = ytransaction_encode_state_from_snapshot_v1(txn.get(), bytes.constData(),
                                                            checkedLength(bytes.size()), &length);
    return takeBinary(data, length);
}

Texts ProjectDoc::texts() const {
    Texts result;
    const Transaction txn = readTransaction(native_->doc.get());
    forEachEntry(native_->files, txn.get(), [&](const char *key, const YOutput *value) {
        if (value->tag == Y_TEXT)
            result[QString::fromUtf8(key)] =
                takeString(ytext_string(youtput_read_ytext(value), txn.get()));
    });
    return result;
}

std::optional<QString> ProjectDoc::text(const QString &path) const {
    const Transaction txn = readTransaction(native_->doc.get());
    const Branch *text = native_->fileText(txn.get(), path);
    if (text == nullptr)
        return std::nullopt;
    return takeString(ytext_string(text, txn.get()));
}

template <typename Edit> bool ProjectDoc::localEdit(Edit &&edit) {
    native_->pendingDeleted = IdSet();
    bool changed = false;
    native_->local = true;
    try {
        const Transaction txn = writeTransaction(native_->doc.get());
        changed = edit(txn.get());
    } catch (...) {
        native_->local = false;
        throw;
    }
    native_->local = false;
    if (!native_->pendingDeleted.empty())
        logDeletions(native_->pendingDeleted);
    return changed;
}

bool ProjectDoc::edit(const QString &path, qsizetype position, qsizetype removed,
                      const QString &inserted) {
    const std::optional<QString> current = text(path);
    if (!current || !validRange(*current, position, removed))
        return false;
    if (removed == 0 && inserted.isEmpty())
        return true;
    return localEdit([&](YTransaction *txn) {
        const Branch *text = native_->fileText(txn, path);
        if (removed > 0)
            ytext_remove_range(text, txn, checkedLength(position), checkedLength(removed));
        if (!inserted.isEmpty())
            ytext_insert(text, txn, checkedLength(position), inserted.toUtf8().constData(),
                         nullptr);
        return true;
    });
}

bool ProjectDoc::addFile(const QString &path, const QString &text) {
    if (path.isEmpty() || this->text(path))
        return false;
    return localEdit([&](YTransaction *txn) {
        insertFile(native_->files, txn, path, text);
        return true;
    });
}

bool ProjectDoc::removeFile(const QString &path) {
    if (!text(path))
        return false;
    return localEdit([&](YTransaction *txn) {
        return ymap_remove(native_->files, txn, path.toUtf8().constData()) != 0;
    });
}

} // namespace peertype::doc
