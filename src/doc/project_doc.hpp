#pragma once

#include "doc/yrs_codec.hpp"

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace peertype::doc {

// Project files by path ("main.typ"), as text.
using Texts = std::map<QString, QString>;

// How one file changed: added (with its text), removed, or edited (positions in UTF-16).
struct FileChange {
    enum class Kind { Added, Removed, Edited };
    Kind kind{Kind::Edited};
    QString path;
    qsizetype position{0};
    qsizetype removed{0};
    QString inserted; // the new text for Edited, the whole text for Added
    bool operator==(const FileChange &) const = default;
};

// Who a Yrs client id belongs to, as that device announced it in the document.
struct ClientInfo {
    QByteArray device; // the device's public signing key
    QString name;
    QString email;
    qint64 registered{0}; // milliseconds since the epoch
    bool operator==(const ClientInfo &) const = default;
};

// A live session's text: one Yrs document holding the project's text files, which devices
// keep in sync by exchanging updates (docs/design.md, "The project document"). Besides the
// files it holds who each client id belongs to and what each client deleted, so that commits
// can be attributed. Everything received is untrusted: malformed updates are refused.
class ProjectDoc {
  public:
    // client 0 picks a random client id.
    explicit ProjectDoc(std::uint64_t client = 0);
    ~ProjectDoc();
    ProjectDoc(const ProjectDoc &) = delete;
    ProjectDoc &operator=(const ProjectDoc &) = delete;

    // The client id that builds a commit's starting state, the same on every device.
    [[nodiscard]] static std::uint64_t seedClient(QByteArrayView commit);
    // The starting state for a commit's text files: the same bytes on every device.
    [[nodiscard]] static QByteArray seedUpdate(QByteArrayView commit, const Texts &files);

    [[nodiscard]] std::uint64_t client() const;

    // Applies a peer's update and says which files it changed; nullopt if it is malformed.
    std::optional<std::vector<FileChange>> apply(QByteArrayView update);
    [[nodiscard]] QByteArray stateVector() const;
    // What a peer with this state vector lacks; everything for an empty one.
    [[nodiscard]] QByteArray update(QByteArrayView stateVector = {}) const;
    [[nodiscard]] Snapshot snapshot() const;
    // The document as of a snapshot, as an update for an empty document; empty if Yrs refuses.
    [[nodiscard]] QByteArray updateAt(const Snapshot &snapshot) const;

    [[nodiscard]] Texts texts() const;
    [[nodiscard]] std::optional<QString> text(const QString &path) const;

    // Local edits. They return false, changing nothing, for a missing (or, when adding,
    // existing) file or a position that is out of range or inside a surrogate pair.
    bool edit(const QString &path, qsizetype position, qsizetype removed, const QString &inserted);
    bool addFile(const QString &path, const QString &text);
    bool removeFile(const QString &path);

    // Session metadata, written by the device it describes.
    void registerClient(const ClientInfo &info);
    [[nodiscard]] std::map<std::uint64_t, ClientInfo> clients() const;
    // What each client deleted locally, from the logs clients keep in the document.
    [[nodiscard]] std::map<std::uint64_t, IdSet> deletions() const;
    // The commit the session's text is based on (lowercase hex), set by the scribe.
    void setBase(const QByteArray &commit);
    [[nodiscard]] QByteArray base() const;

    struct Native; // the Yrs side, in project_doc_native.hpp

  private:
    template <typename Edit> bool localEdit(Edit &&edit);
    void logDeletions(const IdSet &deleted);
    std::unique_ptr<Native> native_;
};

// The edits that turn before into after for one file: one replacement, found by trimming the
// common start and end.
[[nodiscard]] FileChange textDifference(const QString &path, const QString &before,
                                        const QString &after);
// The changes that turn one set of files into another: removals and edits, then additions,
// each in path order.
[[nodiscard]] std::vector<FileChange> differences(const Texts &before, const Texts &after);

} // namespace peertype::doc
