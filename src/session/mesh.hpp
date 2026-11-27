#pragma once

#include "session/identity.hpp"

#include "p2pdc/node.h"

#include <QByteArray>
#include <QObject>

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <optional>

namespace peertype::session {

// Where devices meet and how they reach each other.
struct NetworkConfig {
    bool enabled{true};
    p2pdc::DiscoveryConfig discovery;
    p2pdc::IceConfig ice;
};

// The public servers PeerType uses by default (those PeerChalk uses), with environment
// overrides: PEERTYPE_NETWORK=off, PEERTYPE_BOOTSTRAP=host:port,..., PEERTYPE_DISCOVERY (p2pdc
// backends, separated by ';'), PEERTYPE_STUN=host:port,..., PEERTYPE_TURN=user:pass@host:port or
// "none". Throws std::invalid_argument for a malformed override.
// Servers chosen in Settings, used where the environment says nothing; empty: the default.
struct NetworkOverrides {
    QString bootstrap; // host:port,...
    QString discovery; // backends, one per line or separated by ';'
    QString stun;
    QString turn;
};
[[nodiscard]] NetworkConfig defaultNetwork(const NetworkOverrides &overrides = {});

// How a connection reaches a peer.
struct PeerLink {
    QString route; // "direct", "relay" or "" while unknown
    int roundTripMs{-1};
};

// Every device holding the same secret finds the others and connects to each over an
// authenticated WebRTC channel: a full mesh. Messages arrive whole and in order per peer
// (large ones travel in parts); datagrams may be lost. Devices are named by their public
// signing keys. Runs on the thread it was made on.
class Mesh : public QObject {
    Q_OBJECT

  public:
    explicit Mesh(const DeviceKeys &keys, QObject *parent = nullptr);
    ~Mesh() override;

    // Starts finding peers for this secret (32 bytes). Status reports progress and failures.
    void start(const NetworkConfig &config, const QByteArray &secret);
    void stop();
    [[nodiscard]] bool running() const { return node_ != nullptr; }

    [[nodiscard]] QByteArray device() const { return keys_.signingPublic; }
    [[nodiscard]] std::vector<QByteArray> readyPeers() const;
    [[nodiscard]] QString status() const { return status_; }
    [[nodiscard]] PeerLink link(const QByteArray &device) const;

    // Queues a message for a ready peer; false if the peer is not connected.
    bool send(const QByteArray &device, const QByteArray &message);
    // Sends a datagram if the peer's datagram channel is open (at most 1024 bytes).
    void sendDatagram(const QByteArray &device, const QByteArray &message);

    static constexpr qsizetype maxMessageBytes = qsizetype{256} * 1024 * 1024;

  signals:
    void peerReady(const QByteArray &device);
    void peerGone(const QByteArray &device);
    void received(const QByteArray &device, const QByteArray &message);
    void datagramReceived(const QByteArray &device, const QByteArray &message);
    void statusChanged();

  private:
    using Key = p2pdc::SigningPublicKey;
    struct Peer;

    p2pdc::Executor executor();
    p2pdc::Scheduler scheduler();
    void setStatus(const QString &status);
    void nodeStarted(p2pdc::NodeStartResult result);
    bool watch();
    bool announce();
    bool listen();
    void tryConnect();
    void scheduleRetry();
    void connectPeer(const Key &key, Peer &peer);
    void request(p2pdc::IncomingRequestId id, p2pdc::Advertisement advertisement);
    p2pdc::ConnectionHandlers handlers(const Key &key, std::uint64_t generation);
    void connectionState(const Key &key, std::uint64_t generation, p2pdc::ConnectionState state);
    void receive(const Key &key, std::uint64_t generation, p2pdc::Bytes bytes);
    void flush(const Key &key);
    void drop(const Key &key, std::uint64_t generation, const QString &reason);
    Peer *find(const QByteArray &device);
    void updateStatus();

    DeviceKeys keys_;
    std::shared_ptr<std::atomic_bool> alive_ = std::make_shared<std::atomic_bool>(true);
    p2pdc::DiscoveryCapability capability_{};
    p2pdc::IceConfig ice_;
    std::unique_ptr<p2pdc::Node> node_;
    std::unique_ptr<p2pdc::Subscription> watch_;
    std::unique_ptr<p2pdc::Lease> lease_;
    std::unique_ptr<p2pdc::IncomingListener> listener_;
    std::map<Key, std::unique_ptr<Peer>> peers_;
    std::uint64_t nextGeneration_{0};
    std::uint64_t epoch_{0};
    bool published_{false};
    bool caughtUp_{false};
    QString status_{QStringLiteral("Offline")};
};

} // namespace peertype::session
