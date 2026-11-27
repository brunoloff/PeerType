#pragma once

#include "project/project.hpp"
#include "session/mesh.hpp"
#include "session/messages.hpp"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <map>
#include <optional>

namespace peertype::session {

// What this device knows about another in the session.
struct PeerState {
    std::optional<Hello> hello;
    bool synced{false};   // it told us what it has, so updates can follow
    QByteArray sentState; // our state vector when we last sent it an update
    std::optional<Cursor> cursor;
    // Decided when its hello arrives: the same protocol, and text from the same commit. Later
    // pushes move both sides' base together, through the document.
    bool compatible{false};
};

// A live session on the open project (docs/design.md, "Live sessions"): devices holding the
// project's session secret find each other, exchange Yrs updates for the text, and show
// each other's cursors. Peers whose text starts from another commit are listed but not
// synced. The scribe (scribe.hpp) commits for the session.
class LiveSession : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QVariantList people READ people NOTIFY peopleChanged)
    Q_PROPERTY(QVariantList cursors READ cursors NOTIFY cursorsChanged)
    Q_PROPERTY(int myColor READ myColor NOTIFY peopleChanged)
    Q_PROPERTY(QString inviteCode READ inviteCode NOTIFY activeChanged)
    Q_PROPERTY(QString repositoryUrl READ repositoryUrl NOTIFY activeChanged)

  public:
    LiveSession(project::Project &project, const DeviceKeys &keys, QObject *parent = nullptr);
    ~LiveSession() override;

    void setNetwork(const NetworkConfig &config) { network_ = config; }

    // Started (with a secret), whether or not the network is reachable.
    [[nodiscard]] bool active() const { return !secret_.isEmpty(); }
    [[nodiscard]] QString status() const;
    [[nodiscard]] QVariantList people() const;
    [[nodiscard]] QVariantList cursors() const;
    [[nodiscard]] const std::map<QByteArray, PeerState> &peers() const { return peers_; }
    [[nodiscard]] QByteArray device() const { return mesh_.device(); }
    [[nodiscard]] Mesh &mesh() { return mesh_; }

    // Starts a session for the open project with its secret (made on first use); returns the
    // invite code others join with.
    Q_INVOKABLE QString start();
    // Joins with an invite code; false if the code is not one.
    Q_INVOKABLE bool join(const QString &code);
    Q_INVOKABLE void leave();
    [[nodiscard]] QString inviteCode() const;
    // A new secret: whoever had the old code must be given the new one.
    Q_INVOKABLE void renewCode();
    [[nodiscard]] QString repositoryUrl() const;
    [[nodiscard]] int myColor() const;
    Q_INVOKABLE void setCursor(const QString &path, int position, int anchor);

    // For the scribe: whether this device can push, and sending to every compatible peer.
    void setCanPush(bool canPush);
    [[nodiscard]] bool canPush() const { return canPush_; }
    void broadcast(const Message &message);
    void sendTo(const QByteArray &device, const Message &message);
    // Sends the document's changes soon, for changes made other than by editing.
    void sendSoon() { updates_.start(); }

  signals:
    void activeChanged();
    void statusChanged();
    void peopleChanged();
    void cursorsChanged();
    // A message the session does not handle itself (the scribe's).
    void repoMessage(const QByteArray &device, const peertype::session::Message &message);

  private:
    void peerReady(const QByteArray &device);
    void peerGone(const QByteArray &device);
    void received(const QByteArray &device, const QByteArray &bytes);
    void handle(const QByteArray &device, PeerState &peer, const Message &message);
    void sendUpdates();
    void sendCursor();
    [[nodiscard]] Hello hello() const;
    void startWith(const QByteArray &secret);

    project::Project &project_;
    DeviceKeys keys_;
    Mesh mesh_;
    NetworkConfig network_;
    QByteArray secret_;
    std::map<QByteArray, PeerState> peers_;
    std::optional<Cursor> cursor_;
    bool canPush_{false};
    QTimer updates_;
    QTimer cursorRefresh_;
};

// Invite codes: "peertype:", the session secret in base64url and, when known, "." and the
// repository's address in base64url, so that someone without a clone can make one.
struct Invite {
    QByteArray secret;
    QString repository;
};
[[nodiscard]] QString inviteCodeFor(const QByteArray &secret, const QString &repository);
[[nodiscard]] std::optional<Invite> parseInvite(const QString &code);
// The secret saved for a project folder on this device, if any; and saving one.
[[nodiscard]] std::optional<QByteArray> savedSecret(const QString &folder);
void saveSecret(const QString &folder, const QByteArray &secret);

} // namespace peertype::session
