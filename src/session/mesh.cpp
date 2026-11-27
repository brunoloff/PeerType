// Mesh: the node, its lifetime, and sending. Finding and connecting peers is in
// mesh_discovery.cpp, following p2pdc's shared-text example.
#include "session/mesh.hpp"

#include "session/mesh_peer.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QTimer>

#include <cstring>

namespace peertype::session {

using namespace p2pdc;

Mesh::Mesh(const DeviceKeys &keys, QObject *parent) : QObject(parent), keys_(keys) {}

Mesh::~Mesh() {
    alive_->store(false);
    peers_.clear();
    listener_.reset();
    watch_.reset();
    lease_.reset();
    node_.reset();
}

Executor Mesh::executor() {
    auto *application = QCoreApplication::instance();
    auto alive = alive_;
    return [application, alive](std::function<void()> task) {
        if (application != nullptr && alive->load())
            QMetaObject::invokeMethod(
                application,
                [alive, task = std::move(task)] {
                    if (alive->load())
                        task();
                },
                Qt::QueuedConnection);
    };
}

Scheduler Mesh::scheduler() {
    QPointer<Mesh> self(this);
    return [self](std::chrono::milliseconds delay, std::function<void()> task) {
        auto canceled = std::make_shared<std::atomic_bool>(false);
        if (!self)
            return std::function<void()>([] {});
        QTimer::singleShot(delay, self, [self, canceled, task = std::move(task)] {
            if (self && !canceled->load())
                task();
        });
        return std::function<void()>([canceled] { canceled->store(true); });
    };
}

void Mesh::setStatus(const QString &status) {
    if (status_ == status)
        return;
    status_ = status;
    emit statusChanged();
}

void Mesh::start(const NetworkConfig &config, const QByteArray &secret) {
    if (node_ || !config.enabled || secret.size() != static_cast<qsizetype>(capability_size)) {
        if (!config.enabled)
            setStatus(QStringLiteral("Offline (networking is turned off)"));
        return;
    }
    std::memcpy(capability_.data(), secret.constData(), capability_size);
    ice_ = config.ice;
    const auto *seed = reinterpret_cast<const std::byte *>(keys_.signingSeed.constData());
    const auto *box = reinterpret_cast<const std::byte *>(keys_.recipientSecret.constData());
    auto created = Node::create_with_identity(config.discovery, executor(), ByteView(seed, 32),
                                              ByteView(box, 32));
    auto *node = std::get_if<std::unique_ptr<Node>>(&created);
    if (node == nullptr) {
        setStatus(QStringLiteral("Could not start networking"));
        return;
    }
    node_ = std::move(*node);
    setStatus(QStringLiteral("Starting discovery…"));
    if (!node_->start([this](NodeStartResult result) { nodeStarted(std::move(result)); })) {
        node_.reset();
        setStatus(QStringLiteral("Could not start discovery"));
    }
}

void Mesh::nodeStarted(NodeStartResult result) {
    if (result.status != NodeStartStatus::Started || !watch() || !announce()) {
        watch_.reset();
        lease_.reset();
        node_.reset();
        setStatus(QStringLiteral("Could not start discovery"));
        return;
    }
    setStatus(QStringLiteral("Looking for others…"));
    scheduleRetry();
}

void Mesh::stop() {
    ++epoch_;
    std::vector<QByteArray> gone;
    for (const auto &[key, peer] : peers_)
        if (peer->ready)
            gone.push_back(toQByteArray(key));
    peers_.clear();
    listener_.reset();
    watch_.reset();
    lease_.reset();
    published_ = caughtUp_ = false;
    if (node_) {
        Node *stopping = node_.release();
        // The node finishes its shutdown on its own; it is deleted once it has.
        if (!stopping->shutdown([stopping](NodeStopResult) {
                QTimer::singleShot(0, [stopping] { delete stopping; });
            }))
            delete stopping;
    }
    for (const QByteArray &device : gone)
        emit peerGone(device);
    setStatus(QStringLiteral("Offline"));
}

std::vector<QByteArray> Mesh::readyPeers() const {
    std::vector<QByteArray> ready;
    for (const auto &[key, peer] : peers_)
        if (peer->ready)
            ready.push_back(toQByteArray(key));
    return ready;
}

PeerLink Mesh::link(const QByteArray &device) const {
    const auto found = peers_.find(toKey(device));
    if (found == peers_.end() || !found->second->connection)
        return {};
    const Connection &connection = *found->second->connection;
    const RouteKind kind = connection.route().current;
    const auto rtt = connection.round_trip_time();
    return {kind == RouteKind::Direct        ? QStringLiteral("direct")
            : kind == RouteKind::TurnRelayed ? QStringLiteral("relay")
                                             : QString(),
            rtt ? static_cast<int>(rtt->count()) : -1};
}

Mesh::Peer *Mesh::find(const QByteArray &device) {
    for (auto &[key, peer] : peers_)
        if (toQByteArray(key) == device)
            return peer.get();
    return nullptr;
}

bool Mesh::send(const QByteArray &device, const QByteArray &message) {
    Peer *peer = find(device);
    if (peer == nullptr || !peer->ready || !peer->connection)
        return false;
    for (QByteArray &part : splitMessage(message))
        peer->outbox.push_back(std::move(part));
    flush(toKey(device));
    return true;
}

void Mesh::sendDatagram(const QByteArray &device, const QByteArray &message) {
    Peer *peer = find(device);
    if (peer != nullptr && peer->ready && peer->connection &&
        peer->connection->datagrams_available())
        (void)peer->connection->send_datagram(toByteView(message));
}

// Sends what waits for a peer until the connection pushes back; on_writable resumes it.
void Mesh::flush(const Key &key) {
    const auto found = peers_.find(key);
    if (found == peers_.end() || !found->second->connection)
        return;
    Peer &peer = *found->second;
    while (!peer.outbox.empty()) {
        const SendStatus status = peer.connection->send(toByteView(peer.outbox.front()));
        if (status == SendStatus::Accepted)
            peer.outbox.pop_front();
        else if (status == SendStatus::Backpressure || status == SendStatus::NotReady)
            return;
        else
            return drop(key, peer.generation, QStringLiteral("could not send"));
    }
}

void Mesh::updateStatus() {
    if (!node_)
        return;
    const auto ready = readyPeers().size();
    setStatus(ready == 0
                  ? QStringLiteral("Looking for others…")
                  : QStringLiteral("Connected to %1 %2")
                        .arg(ready)
                        .arg(ready == 1 ? QStringLiteral("device") : QStringLiteral("devices")));
}

} // namespace peertype::session
