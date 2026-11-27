// Mesh: finding peers through discovery, connecting, and receiving. As in p2pdc's shared-text
// example, the device with the lower key connects and the other accepts.
#include "session/mesh.hpp"

#include "session/mesh_peer.hpp"

#include <QTimer>

namespace peertype::session {

using namespace p2pdc;

namespace {
// Room for a whole part (1 MiB and its header); p2pdc allows up to 4 MiB.
ConnectOptions connectOptions() {
    ConnectOptions options;
    options.max_message_bytes = 2 * 1024 * 1024;
    options.max_pending_bytes = 4 * 1024 * 1024; // the most p2pdc allows
    return options;
}
} // namespace

bool Mesh::watch() {
    auto result = node_->watch(
        capability_, scheduler(), {},
        {[this](Advertisement value, PeerEvent event) {
             if (!node_->identity() || value.signing_public_key == node_->identity()->signing_key)
                 return;
             auto &peer = peers_[value.signing_public_key];
             if (!peer)
                 peer = std::make_unique<Peer>();
             if (event == PeerEvent::Expired) {
                 if (peer->advertisement &&
                     peer->advertisement->fields.instance_id == value.fields.instance_id)
                     peer->advertisement.reset();
             } else {
                 peer->advertisement = std::move(value);
                 tryConnect();
             }
         },
         [this](bool ok) {
             caughtUp_ = ok;
             if (ok)
                 tryConnect();
         },
         [this](WatchError) { setStatus(QStringLiteral("Discovery failed; retrying…")); }});
    auto *value = std::get_if<std::unique_ptr<Subscription>>(&result);
    if (value == nullptr)
        return false;
    watch_ = std::move(*value);
    return true;
}

bool Mesh::announce() {
    auto result =
        node_->announce(capability_, scheduler(), {},
                        {[this] {
                             published_ = true;
                             tryConnect();
                         },
                         [this](AnnouncementError error) {
                             if (error != AnnouncementError::Retrying)
                                 setStatus(QStringLiteral("Could not announce this device"));
                         }});
    auto *value = std::get_if<std::unique_ptr<Lease>>(&result);
    if (value == nullptr)
        return false;
    lease_ = std::move(*value);
    return true;
}

bool Mesh::listen() {
    IncomingOptions options;
    options.persistent = true;
    IncomingHandlers callbacks;
    callbacks.on_error = [this](IncomingError) {
        auto *failed = listener_.get();
        const auto epoch = epoch_;
        QTimer::singleShot(0, this, [this, failed, epoch] {
            if (epoch == epoch_ && listener_.get() == failed)
                listener_.reset(); // listened again on the next retry
        });
    };
    callbacks.on_request_identified = [this](IncomingRequestId id, Advertisement peer) {
        request(id, std::move(peer));
    };
    callbacks.on_overflow = [] {};
    auto result = node_->listen(*lease_, *watch_, scheduler(), options, std::move(callbacks));
    auto *value = std::get_if<std::unique_ptr<IncomingListener>>(&result);
    if (value == nullptr)
        return false;
    listener_ = std::move(*value);
    return true;
}

void Mesh::tryConnect() {
    if (!node_ || !published_ || !caughtUp_ || !watch_ || !lease_ || !node_->identity())
        return;
    if (!listener_ && !listen())
        return;
    const Key own = node_->identity()->signing_key;
    for (auto &[key, peer] : peers_)
        if (own < key && !peer->connection && peer->advertisement &&
            watch_->is_current(*peer->advertisement))
            connectPeer(key, *peer);
}

void Mesh::scheduleRetry() {
    const auto epoch = epoch_;
    QTimer::singleShot(std::chrono::milliseconds(1500), this, [this, epoch] {
        if (!node_ || epoch != epoch_)
            return;
        tryConnect();
        scheduleRetry();
    });
}

void Mesh::connectPeer(const Key &key, Peer &peer) {
    const auto generation = ++nextGeneration_;
    auto result = node_->connect(*lease_, *watch_, *peer.advertisement, ice_, scheduler(),
                                 connectOptions(), handlers(key, generation));
    if (auto *connection = std::get_if<std::unique_ptr<Connection>>(&result)) {
        peer.generation = generation;
        peer.connection = std::move(*connection);
    }
}

void Mesh::request(IncomingRequestId id, Advertisement advertisement) {
    const Key key = advertisement.signing_public_key;
    if (!node_ || !watch_->is_current(advertisement) || !node_->identity() ||
        key >= node_->identity()->signing_key) {
        (void)listener_->reject(id);
        return;
    }
    auto &peer = peers_[key];
    if (!peer)
        peer = std::make_unique<Peer>();
    if (peer->connection) {
        (void)listener_->reject(id);
        return;
    }
    const auto generation = ++nextGeneration_;
    auto result = node_->accept(*listener_, id, ice_, scheduler(), connectOptions(),
                                handlers(key, generation));
    if (auto *connection = std::get_if<std::unique_ptr<Connection>>(&result)) {
        peer->advertisement = std::move(advertisement);
        peer->generation = generation;
        peer->connection = std::move(*connection);
    } else {
        (void)listener_->reject(id);
    }
}

ConnectionHandlers Mesh::handlers(const Key &key, std::uint64_t generation) {
    ConnectionHandlers result{
        [this, key, generation](ConnectionState state) { connectionState(key, generation, state); },
        [](RouteInfo) {},
        [this, key, generation](Bytes bytes) { receive(key, generation, std::move(bytes)); },
        [this, key, generation] {
            const auto found = peers_.find(key);
            if (found != peers_.end() && found->second->generation == generation)
                flush(key);
        },
        [this, key, generation](ConnectError) { drop(key, generation, QStringLiteral("failed")); },
        [](ConnectionStatus) {}};
    result.on_datagram = [this, key, generation](Bytes bytes) {
        const auto found = peers_.find(key);
        if (found != peers_.end() && found->second->generation == generation &&
            found->second->ready)
            emit datagramReceived(toQByteArray(key), toQByteArray(bytes));
    };
    return result;
}

void Mesh::connectionState(const Key &key, std::uint64_t generation, ConnectionState state) {
    const auto found = peers_.find(key);
    if (found == peers_.end() || found->second->generation != generation)
        return;
    Peer &peer = *found->second;
    if (state == ConnectionState::Ready && !peer.ready) {
        peer.ready = true;
        peer.outbox.clear();
        peer.assembler = Assembler(maxMessageBytes);
        updateStatus();
        emit peerReady(toQByteArray(key));
    } else if (state == ConnectionState::Failed || state == ConnectionState::Closed) {
        drop(key, generation, QStringLiteral("closed"));
    }
}

void Mesh::receive(const Key &key, std::uint64_t generation, Bytes bytes) {
    const auto found = peers_.find(key);
    if (found == peers_.end() || found->second->generation != generation || !found->second->ready)
        return;
    const Assembler::Status status = found->second->assembler.add(toQByteArray(bytes));
    if (status == Assembler::Status::Invalid)
        drop(key, generation, QStringLiteral("sent malformed parts"));
    else if (status == Assembler::Status::Complete)
        emit received(toQByteArray(key), found->second->assembler.take());
}

// Forgets a connection (later, outside p2pdc's callback); discovery connects again.
void Mesh::drop(const Key &key, std::uint64_t generation, const QString &reason) {
    Q_UNUSED(reason);
    const auto found = peers_.find(key);
    if (found == peers_.end() || found->second->generation != generation)
        return;
    const bool wasReady = found->second->ready;
    found->second->ready = false;
    found->second->outbox.clear();
    QTimer::singleShot(0, this, [this, key, generation] {
        const auto peer = peers_.find(key);
        if (peer != peers_.end() && peer->second->generation == generation)
            peer->second->connection.reset();
    });
    if (wasReady) {
        updateStatus();
        emit peerGone(toQByteArray(key));
    }
}

} // namespace peertype::session
