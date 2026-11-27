#pragma once

// Mesh's per-peer state and conversions, shared by its source files.
#include "session/mesh.hpp"
#include "session/mesh_parts.hpp"

#include <cstring>

namespace peertype::session {

struct Mesh::Peer {
    std::optional<p2pdc::Advertisement> advertisement;
    std::unique_ptr<p2pdc::Connection> connection;
    std::uint64_t generation{0};
    bool ready{false};
    std::deque<QByteArray> outbox;
    Assembler assembler{Mesh::maxMessageBytes};
};

inline QByteArray toQByteArray(const p2pdc::SigningPublicKey &key) {
    return QByteArray(reinterpret_cast<const char *>(key.data()),
                      static_cast<qsizetype>(key.size()));
}

inline p2pdc::SigningPublicKey toKey(const QByteArray &device) {
    p2pdc::SigningPublicKey key{};
    if (device.size() == static_cast<qsizetype>(key.size()))
        std::memcpy(key.data(), device.constData(), key.size());
    return key;
}

inline p2pdc::ByteView toByteView(const QByteArray &bytes) {
    return {reinterpret_cast<const std::byte *>(bytes.constData()),
            static_cast<std::size_t>(bytes.size())};
}

inline QByteArray toQByteArray(const p2pdc::Bytes &bytes) {
    return QByteArray(reinterpret_cast<const char *>(bytes.data()),
                      static_cast<qsizetype>(bytes.size()));
}

} // namespace peertype::session
