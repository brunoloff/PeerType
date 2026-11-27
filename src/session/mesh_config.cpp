// The default network for sessions, and its environment overrides.
#include "session/mesh.hpp"

#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <stdexcept>

namespace peertype::session {
namespace {

// PeerChalk's servers and the public ones it relies on (PeerChalk src/sync/network_defaults.hpp).
const QStringList defaultBootstrap{QStringLiteral("bootstrap.jami.net:4222"),
                                   QStringLiteral("89.168.35.4:4222")};
const QStringList defaultStun{QStringLiteral("stun.cloudflare.com:3478"),
                              QStringLiteral("stun.l.google.com:19302")};
const QString defaultTurn = QStringLiteral("peerchalk:peerchalk-open-relay@89.168.35.4:3478");
const QStringList defaultDiscovery{
    QStringLiteral("opendht https://dhtproxy.jami.net https://89-168-35-4.sslip.io"),
    QStringLiteral("nostr wss://nos.lol"), QStringLiteral("nostr wss://relay.primal.net"),
    QStringLiteral("mqtt wss://broker.hivemq.com:8884/mqtt"),
    QStringLiteral("peerjs wss://0.peerjs.com/peerjs peerjs")};

struct HostPort {
    std::string host;
    std::uint16_t port;
};

HostPort hostPort(const QString &text, const char *what) {
    const qsizetype colon = text.lastIndexOf(QLatin1Char(':'));
    bool ok = false;
    const uint port = colon > 0 ? text.mid(colon + 1).toUInt(&ok) : 0;
    if (!ok || port == 0 || port > 65535)
        throw std::invalid_argument(std::string(what) + " must be host:port");
    return {text.left(colon).trimmed().toStdString(), static_cast<std::uint16_t>(port)};
}

// The environment, else the setting, else the default.
QStringList setting(const char *variable, const QString &chosen, const QStringList &fallback,
                    const QString &separators) {
    QString value = qEnvironmentVariable(variable).trimmed();
    if (value.isEmpty())
        value = chosen.trimmed();
    return value.isEmpty()
               ? fallback
               : value.split(QRegularExpression(QLatin1Char('[') + separators + QLatin1Char(']')),
                             Qt::SkipEmptyParts);
}

std::vector<p2pdc::DiscoveryBackend> backends(const QStringList &lines) {
    std::vector<p2pdc::DiscoveryBackend> result;
    for (const QString &line : lines) {
        if (line.trimmed() == QStringLiteral("none"))
            continue;
        const auto backend = p2pdc::parse_discovery_backend(line.trimmed().toStdString());
        if (!backend)
            throw std::invalid_argument("Not a discovery server: " + line.toStdString());
        result.push_back(*backend);
    }
    return result;
}

void addTurn(p2pdc::IceConfig &ice, const QString &turn) {
    if (turn == QStringLiteral("none"))
        return;
    const qsizetype at = turn.lastIndexOf(QLatin1Char('@'));
    const QStringList credentials = turn.left(at).split(QLatin1Char(':'));
    if (at <= 0 || credentials.size() != 2)
        throw std::invalid_argument("A TURN server must be user:password@host:port");
    const HostPort server = hostPort(turn.mid(at + 1), "A TURN server");
    ice.servers.emplace_back(p2pdc::TurnServer{
        server.host, server.port, credentials[0].toStdString(), credentials[1].toStdString()});
}

} // namespace

NetworkConfig defaultNetwork(const NetworkOverrides &overrides) {
    NetworkConfig config;
    config.enabled = qEnvironmentVariable("PEERTYPE_NETWORK") != QStringLiteral("off");
    // A fixed DHT port lets instances on one computer bootstrap from each other (for trying).
    config.discovery.bind_port =
        static_cast<std::uint16_t>(qEnvironmentVariableIntValue("PEERTYPE_DHT_PORT"));
    for (const QString &entry : setting("PEERTYPE_BOOTSTRAP", overrides.bootstrap, defaultBootstrap,
                                        QStringLiteral(",\\n"))) {
        const HostPort server = hostPort(entry.trimmed(), "A bootstrap node");
        config.discovery.bootstrap_servers.push_back({server.host, server.port});
    }
    config.discovery.discovery_backends = backends(setting(
        "PEERTYPE_DISCOVERY", overrides.discovery, defaultDiscovery, QStringLiteral(";\\n")));
    for (const QString &entry :
         setting("PEERTYPE_STUN", overrides.stun, defaultStun, QStringLiteral(",\\n"))) {
        if (entry.trimmed() == QStringLiteral("none"))
            continue;
        const HostPort server = hostPort(entry.trimmed(), "A STUN server");
        config.ice.servers.emplace_back(p2pdc::StunServer{server.host, server.port});
    }
    const QString turn = qEnvironmentVariable("PEERTYPE_TURN").trimmed();
    addTurn(config.ice, !turn.isEmpty()                       ? turn
                        : !overrides.turn.trimmed().isEmpty() ? overrides.turn.trimmed()
                                                              : defaultTurn);
    return config;
}

} // namespace peertype::session
