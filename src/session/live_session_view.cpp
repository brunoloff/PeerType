// LiveSession as the interface shows it: the people in the session and their cursors.
#include "session/live_session.hpp"

#include <QVariantMap>

namespace peertype::session {

QVariantList LiveSession::people() const {
    QVariantList list;
    for (const auto &[device, peer] : peers_) {
        if (!peer.hello)
            continue;
        const PeerLink link = mesh_.link(device);
        list.append(
            QVariantMap{{QStringLiteral("device"), QString::fromLatin1(device.toHex())},
                        {QStringLiteral("name"), peer.hello->name},
                        {QStringLiteral("email"), peer.hello->email},
                        {QStringLiteral("color"), peer.hello->color},
                        {QStringLiteral("canPush"), peer.hello->canPush},
                        {QStringLiteral("compatible"), peer.compatible},
                        {QStringLiteral("base"), QString::fromLatin1(peer.hello->base)},
                        {QStringLiteral("route"), link.route},
                        {QStringLiteral("roundTrip"), link.roundTripMs},
                        {QStringLiteral("editing"), peer.cursor ? peer.cursor->path : QString()}});
    }
    return list;
}

int LiveSession::myColor() const {
    return project::personColor(project_.me().name, project_.me().email);
}

QVariantList LiveSession::cursors() const {
    QVariantList list;
    for (const auto &[device, peer] : peers_) {
        if (!peer.cursor || !peer.hello)
            continue;
        list.append(QVariantMap{{QStringLiteral("name"), peer.hello->name},
                                {QStringLiteral("color"), peer.hello->color},
                                {QStringLiteral("path"), peer.cursor->path},
                                {QStringLiteral("position"), peer.cursor->position},
                                {QStringLiteral("anchor"), peer.cursor->anchor}});
    }
    return list;
}

} // namespace peertype::session
