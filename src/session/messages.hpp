#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

#include <map>
#include <optional>
#include <variant>

namespace peertype::session {

// PeerType's messages between devices in a session, as CBOR maps with a type number. Anything
// received is untrusted: decoding returns nullopt for anything malformed.

// This protocol's version, and the oldest it still talks to.
inline constexpr int protocolVersion = 1;
inline constexpr int minSupportedProtocol = 1;

// First message on every connection: who the device is, and what the session text started
// from. Its device key is the connection's authenticated one, so it is not repeated.
struct Hello {
    int protocol{protocolVersion};
    int minProtocol{minSupportedProtocol};
    QByteArray base; // the commit the sender's text is based on (hex), empty if none
    QString name;
    QString email;
    int color{0};
    bool canPush{false}; // whether this device can be the scribe
    bool operator==(const Hello &) const = default;
};

// "Here is what I have": the peer answers with an Update holding the rest.
struct SyncRequest {
    QByteArray stateVector;
    bool operator==(const SyncRequest &) const = default;
};

// Changes to the session's Yrs document.
struct Update {
    QByteArray update;
    bool operator==(const Update &) const = default;
};

// A device can now push, or no longer can.
struct RepoStatus {
    bool canPush{false};
    bool operator==(const RepoStatus &) const = default;
};

// The scribe pushed: the branch (or the live branch) at commit holds the document as of the
// snapshot (encoded as doc::encodeSnapshot).
struct RepoPushed {
    QByteArray commit;
    QString ref;
    QByteArray snapshot;
    bool squashed{false}; // true for the real branch, false for an autosave on the live branch
    bool operator==(const RepoPushed &) const = default;
};

// Asks the scribe to save and push now (Ctrl+S on a device that is not the scribe), with the
// commit messages the asker wrote, by author ("Name <email>").
struct PushRequest {
    std::map<QString, QString> messages;
    bool operator==(const PushRequest &) const = default;
};

// Where someone's cursor is, sent as a datagram.
struct Cursor {
    QString path;
    int position{0};
    int anchor{0};
    bool operator==(const Cursor &) const = default;
};

using Message =
    std::variant<Hello, SyncRequest, Update, RepoStatus, RepoPushed, PushRequest, Cursor>;

[[nodiscard]] QByteArray encode(const Message &message);
[[nodiscard]] std::optional<Message> decode(QByteArrayView bytes);

[[nodiscard]] bool protocolsOverlap(const Hello &hello);

} // namespace peertype::session
