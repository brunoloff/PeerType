#pragma once

#include "doc/project_doc.hpp"

#include <QByteArray>
#include <QString>

namespace peertype::session {

// This device's keys for p2pdc, kept in the data folder: an Ed25519 signing seed (its public
// key names the device to peers) and an X25519 secret. Readable by the user only.
struct DeviceKeys {
    QByteArray signingSeed;     // 32 bytes
    QByteArray recipientSecret; // 32 bytes
    QByteArray signingPublic;   // 32 bytes, derived from the seed
};

// The data folder: PEERTYPE_DATA_DIR if set, else the platform's app data folder (filled, the
// first time, from the one the app used while it was called PeerTex).
[[nodiscard]] QString dataFolder();

// Copies the folder from into to when to does not exist yet and from does: keys, settings and
// session secrets move to a renamed app. True when it copied.
bool adoptFolder(const QString &from, const QString &to);

// The device's keys from folder/device.json, made and saved on first use. Throws
// std::runtime_error if they cannot be read or saved.
[[nodiscard]] DeviceKeys loadDeviceKeys(const QString &folder);

// Who this device writes as: git's global user.name and user.email, else the login name.
// PEERTYPE_NAME and PEERTYPE_EMAIL take precedence (for trying two instances on one computer).
[[nodiscard]] doc::ClientInfo localPerson(const DeviceKeys &keys);

} // namespace peertype::session
