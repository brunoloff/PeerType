#include "session/scribe.hpp"

namespace peertype::session {

std::optional<QByteArray> electScribe(const std::vector<ScribeCandidate> &devices) {
    std::optional<QByteArray> scribe;
    for (const ScribeCandidate &device : devices)
        if (device.canPush && (!scribe || device.device < *scribe))
            scribe = device.device;
    return scribe;
}

Scribe::Scribe(project::Project &project, LiveSession &session, QObject *parent)
    : QObject(parent), project_(project), session_(session) {
    autosave_.setSingleShot(true);
    quiet_.setSingleShot(true);
    setIntervals(std::chrono::seconds(30), std::chrono::seconds(60));
    connect(&autosave_, &QTimer::timeout, this, &Scribe::autosave);
    connect(&quiet_, &QTimer::timeout, this, &Scribe::squash);
    connect(&project_, &project::Project::editedLocally, this, &Scribe::edited);
    connect(&project_, &project::Project::fileChanged, this, &Scribe::edited);
    connect(&project_, &project::Project::opened, this, &Scribe::reset);
    connect(&session_, &LiveSession::repoMessage, this, &Scribe::received);
    connect(&session_, &LiveSession::peopleChanged, this, &Scribe::changed);
    // The badge follows edits, but at most a few times a second.
    statusTimer_.setSingleShot(true);
    statusTimer_.setInterval(300);
    connect(&statusTimer_, &QTimer::timeout, this, &Scribe::refreshStatus);
    connect(&project_, &project::Project::authorshipChanged, &statusTimer_,
            qOverload<>(&QTimer::start));
    connect(this, &Scribe::changed, &statusTimer_, qOverload<>(&QTimer::start));
    reset();
}

Scribe::~Scribe() = default;

void Scribe::setIntervals(std::chrono::milliseconds autosave, std::chrono::milliseconds quiet) {
    autosave_.setInterval(autosave);
    quiet_.setInterval(quiet);
}

void Scribe::reset() {
    autosave_.stop();
    quiet_.stop();
    since_ = project_.startSnapshot();
    liveTip_.clear();
    autosavedState_ = project_.doc().stateVector();
    session_.setCanPush(canPush());
    autosavedAt_.clear();
    lastPushedAt_.clear();
    failed_ = false;
    pushMessages_.clear();
    remoteNote_.clear();
    setState({});
    refreshStatus();
}

bool Scribe::canPush() const {
    return project_.repository() && project_.repository()->currentBranch().has_value();
}

std::optional<QByteArray> Scribe::scribeDevice() const {
    std::vector<ScribeCandidate> candidates{{session_.device(), canPush()}};
    for (const auto &[device, peer] : session_.peers())
        if (peer.hello && peer.compatible)
            candidates.push_back({device, peer.hello->canPush});
    return electScribe(candidates);
}

bool Scribe::isScribe() const { return scribeDevice() == session_.device(); }

QString Scribe::scribeName() const {
    const std::optional<QByteArray> device = scribeDevice();
    if (!device)
        return {};
    if (*device == session_.device())
        return project_.me().name;
    const auto found = session_.peers().find(*device);
    return found != session_.peers().end() && found->second.hello ? found->second.hello->name
                                                                  : QString();
}

void Scribe::setState(const QString &state) {
    state_ = state;
    emit changed();
}

std::optional<project::Target> Scribe::target() const {
    const auto &repository = project_.repository();
    const std::optional<QString> branch = repository ? repository->currentBranch() : std::nullopt;
    if (!branch)
        return std::nullopt;
    return project::Target{
        *repository, project_.prefix(), *branch, QStringLiteral("origin"), project_.doc().base(),
        {}};
}

void Scribe::edited() {
    if (!autosave_.isActive())
        autosave_.start();
    quiet_.start();
}

void Scribe::saveAndPush(const QVariantMap &messages) {
    std::map<QString, QString> converted;
    for (auto it = messages.begin(); it != messages.end(); ++it)
        converted[it.key()] = it.value().toString();
    saveAndPush(converted);
}

void Scribe::saveAndPush(const std::map<QString, QString> &messages) {
    const std::optional<QByteArray> scribe = scribeDevice();
    if (!scribe) {
        try {
            project_.save();
            setState(QStringLiteral("Saved to the folder; no one here can push"));
        } catch (const std::exception &error) {
            setState(QString::fromUtf8(error.what()));
        }
    } else if (*scribe == session_.device()) {
        pushMessages_ = messages;
        squash();
    } else {
        session_.sendTo(*scribe, PushRequest{messages});
        setState(QStringLiteral("Asked %1 to push").arg(scribeName()));
    }
}

void Scribe::received(const QByteArray &device, const Message &message) {
    Q_UNUSED(device);
    if (const auto *request = std::get_if<PushRequest>(&message); request && isScribe()) {
        pushMessages_.insert(request->messages.begin(), request->messages.end());
        squash();
    } else if (const auto *pushed = std::get_if<RepoPushed>(&message))
        followPush(*pushed);
    else
        emit changed(); // a peer's RepoStatus may change who is the scribe
}

} // namespace peertype::session
