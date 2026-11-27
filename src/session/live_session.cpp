#include "session/live_session.hpp"

#include <QCryptographicHash>

#include <sodium.h>

namespace peertype::session {

LiveSession::LiveSession(project::Project &project, const DeviceKeys &keys, QObject *parent)
    : QObject(parent), project_(project), keys_(keys), mesh_(keys) {
    connect(&mesh_, &Mesh::peerReady, this, &LiveSession::peerReady);
    connect(&mesh_, &Mesh::peerGone, this, &LiveSession::peerGone);
    connect(&mesh_, &Mesh::received, this, &LiveSession::received);
    connect(&mesh_, &Mesh::statusChanged, this, &LiveSession::statusChanged);
    connect(&mesh_, &Mesh::datagramReceived, this, &LiveSession::received);
    // Edits typed in quick succession go out together.
    updates_.setSingleShot(true);
    updates_.setInterval(30);
    connect(&updates_, &QTimer::timeout, this, &LiveSession::sendUpdates);
    connect(&project_, &project::Project::editedLocally, &updates_, qOverload<>(&QTimer::start));
    // Cursors go out when they move and once a second, since datagrams may be lost.
    cursorRefresh_.setInterval(1000);
    connect(&cursorRefresh_, &QTimer::timeout, this, &LiveSession::sendCursor);
}

LiveSession::~LiveSession() = default;

QString LiveSession::status() const {
    if (!active())
        return QStringLiteral("Not in a session");
    int other = 0;
    for (const auto &[device, peer] : peers_)
        other += peer.hello && !peer.compatible ? 1 : 0;
    return other == 0 ? mesh_.status()
                      : mesh_.status() + QStringLiteral(" (%1 on another commit)").arg(other);
}

Hello LiveSession::hello() const {
    const doc::ClientInfo &me = project_.me();
    return {protocolVersion,
            minSupportedProtocol,
            project_.doc().base(),
            me.name,
            me.email,
            project::personColor(me.name, me.email),
            canPush_};
}

QString LiveSession::start() {
    QByteArray secret = savedSecret(project_.folder()).value_or(QByteArray());
    if (secret.isEmpty()) {
        secret = QByteArray(32, '\0');
        randombytes_buf(secret.data(), 32);
        saveSecret(project_.folder(), secret);
    }
    startWith(secret);
    return inviteCode();
}

QString LiveSession::repositoryUrl() const {
    const auto &repository = project_.repository();
    return repository ? repository->remoteUrl(QStringLiteral("origin")).value_or(QString())
                      : QString();
}

void LiveSession::renewCode() {
    QByteArray secret(32, '\0');
    randombytes_buf(secret.data(), 32);
    saveSecret(project_.folder(), secret);
    leave();
    startWith(secret);
}

bool LiveSession::join(const QString &code) {
    const std::optional<Invite> invite = parseInvite(code);
    if (!invite)
        return false;
    saveSecret(project_.folder(), invite->secret);
    leave();
    startWith(invite->secret);
    return true;
}

void LiveSession::startWith(const QByteArray &secret) {
    secret_ = secret;
    mesh_.start(network_, secret);
    cursorRefresh_.start();
    emit activeChanged();
    emit statusChanged();
}

void LiveSession::leave() {
    if (!active())
        return;
    mesh_.stop();
    secret_.clear();
    peers_.clear();
    cursorRefresh_.stop();
    emit activeChanged();
    emit peopleChanged();
    emit cursorsChanged();
    emit statusChanged();
}

QString LiveSession::inviteCode() const {
    return secret_.isEmpty() ? QString() : inviteCodeFor(secret_, repositoryUrl());
}

void LiveSession::peerReady(const QByteArray &device) {
    peers_[device] = PeerState();
    mesh_.send(device, encode(hello()));
    mesh_.send(device, encode(SyncRequest{project_.doc().stateVector()}));
    emit peopleChanged();
}

void LiveSession::peerGone(const QByteArray &device) {
    peers_.erase(device);
    emit peopleChanged();
    emit cursorsChanged();
    emit statusChanged();
}

void LiveSession::received(const QByteArray &device, const QByteArray &bytes) {
    const auto found = peers_.find(device);
    const std::optional<Message> message = decode(bytes);
    if (found == peers_.end() || !message)
        return; // unknown peers and malformed messages are ignored
    handle(device, found->second, *message);
}

void LiveSession::handle(const QByteArray &device, PeerState &peer, const Message &message) {
    if (const auto *hello = std::get_if<Hello>(&message)) {
        peer.hello = *hello;
        peer.compatible = protocolsOverlap(*hello) && hello->base == project_.doc().base();
        emit peopleChanged();
        emit statusChanged();
    } else if (const auto *status = std::get_if<RepoStatus>(&message)) {
        if (peer.hello)
            peer.hello->canPush = status->canPush;
        emit peopleChanged();
        emit repoMessage(device, message);
    } else if (const auto *cursor = std::get_if<Cursor>(&message)) {
        const bool moved = !peer.cursor || peer.cursor->path != cursor->path;
        peer.cursor = *cursor;
        emit cursorsChanged();
        if (moved)
            emit peopleChanged(); // the file they are editing
    } else if (!peer.compatible) {
        return; // no text from a peer whose text started elsewhere
    } else if (const auto *request = std::get_if<SyncRequest>(&message)) {
        peer.synced = true;
        peer.sentState = project_.doc().stateVector();
        mesh_.send(device, encode(Update{project_.doc().update(request->stateVector)}));
    } else if (const auto *update = std::get_if<Update>(&message)) {
        const QByteArray before = project_.doc().stateVector();
        const project::Person author{peer.hello->name, peer.hello->email};
        if (project_.applyRemote(update->update, author) && project_.doc().stateVector() != before)
            updates_.start(); // pass it on to peers that may not have it
    } else {
        emit repoMessage(device, message);
    }
}

// Sends each synced peer what changed since we last sent it something.
void LiveSession::sendUpdates() {
    const QByteArray now = project_.doc().stateVector();
    for (auto &[device, peer] : peers_) {
        if (!peer.synced || !peer.compatible || peer.sentState == now)
            continue;
        if (mesh_.send(device, encode(Update{project_.doc().update(peer.sentState)})))
            peer.sentState = now;
    }
}

void LiveSession::setCursor(const QString &path, int position, int anchor) {
    const Cursor cursor{path, position, anchor};
    if (cursor_ == cursor)
        return;
    cursor_ = cursor;
    sendCursor();
}

void LiveSession::sendCursor() {
    if (!cursor_)
        return;
    const QByteArray bytes = encode(*cursor_);
    for (const auto &[device, peer] : peers_)
        mesh_.sendDatagram(device, bytes);
}

void LiveSession::setCanPush(bool canPush) {
    if (canPush_ == canPush)
        return;
    canPush_ = canPush;
    broadcast(RepoStatus{canPush});
}

void LiveSession::broadcast(const Message &message) {
    const QByteArray bytes = encode(message);
    for (const auto &[device, peer] : peers_)
        mesh_.send(device, bytes);
}

void LiveSession::sendTo(const QByteArray &device, const Message &message) {
    mesh_.send(device, encode(message));
}

} // namespace peertype::session
