#pragma once

#include "doc/attribution.hpp"
#include "project/publish.hpp"
#include "session/live_session.hpp"

#include <QCoreApplication>
#include <QObject>
#include <QPointer>
#include <QThreadPool>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <chrono>
#include <functional>
#include <optional>

namespace peertype::session {

// A device in the session, as far as choosing the scribe goes.
struct ScribeCandidate {
    QByteArray device;
    bool canPush{false};
};

// The device that commits for the session: the lowest key among those that can push. Every
// device computes it from what it knows, so there is no vote.
[[nodiscard]] std::optional<QByteArray> electScribe(const std::vector<ScribeCandidate> &devices);

// Commits for the session when this device is its scribe (docs/design.md, "Committing"):
// autosaves to the live branch about every 30 seconds while there are edits, and squashes into
// one commit per author and pushes after a minute of quiet or when someone saves. Every device
// writes the texts to its folder at each autosave. Git runs off the interface thread.
class Scribe : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
    Q_PROPERTY(bool isScribe READ isScribe NOTIFY changed)
    Q_PROPERTY(QString scribeName READ scribeName NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canPush READ canPush NOTIFY changed)
    // For the top bar's badge: "local" (nothing to push to), "pushed", "unpushed", "autosaved",
    // "pushing", "failed" or "conflicts"; and its words.
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QStringList unpushedAuthors READ unpushedAuthors NOTIFY statusChanged)
    Q_PROPERTY(QString autosavedAt READ autosavedAt NOTIFY statusChanged)
    Q_PROPERTY(int conflictCount READ conflictCount NOTIFY statusChanged)
    Q_PROPERTY(QString remoteNote READ remoteNote NOTIFY remoteNoteChanged)

  public:
    Scribe(project::Project &project, LiveSession &session, QObject *parent = nullptr);
    ~Scribe() override;

    void setIntervals(std::chrono::milliseconds autosave, std::chrono::milliseconds quiet);
    // Starts over for a newly opened project.
    void reset();

    [[nodiscard]] bool isScribe() const;
    [[nodiscard]] std::optional<QByteArray> scribeDevice() const;
    [[nodiscard]] QString scribeName() const;
    [[nodiscard]] QString state() const { return state_; }
    [[nodiscard]] bool busy() const { return busy_; }
    [[nodiscard]] const doc::Snapshot &since() const { return since_; }
    [[nodiscard]] bool canPush() const;

    [[nodiscard]] QString status() const { return status_; }
    [[nodiscard]] QString statusText() const { return statusText_; }
    [[nodiscard]] QStringList unpushedAuthors() const { return unpushedAuthors_; }
    [[nodiscard]] QString autosavedAt() const { return autosavedAt_; }
    [[nodiscard]] int conflictCount() const { return conflictCount_; }
    [[nodiscard]] QString remoteNote() const { return remoteNote_; }

    // Save & push (Ctrl+S): squashes now if this device is the scribe, else asks the scribe.
    // Messages are by author ("Name <email>"); authors without one get a default message.
    void saveAndPush(const std::map<QString, QString> &messages);
    Q_INVOKABLE void saveAndPush(const QVariantMap &messages = {});
    // The commits a push would make now: [{name, email, color, files, added, removed, message}].
    Q_INVOKABLE QVariantList pushPreview() const;
    // Fetches and says what the remote has that the session does not (remoteNote).
    Q_INVOKABLE void checkRemote();

  signals:
    void changed();
    // The real branch now has commit (pushed by this device or another scribe).
    void pushed(const QByteArray &commit);
    void statusChanged();
    void remoteNoteChanged();

  private:
    // What a squash came to, back from the git thread.
    struct Squashed {
        QByteArray commit;
        bool mergedWithRemote{false};
        bool conflicts{false};
        doc::Texts ours;        // the session's text as committed, before merging
        doc::Texts mergedTexts; // the merge's text
        QString error;
    };
    void edited();
    void autosave();
    void squash();
    void received(const QByteArray &device, const Message &message);
    void finishSquash(const Squashed &result, const doc::Snapshot &snapshot);
    void followPush(const RepoPushed &pushed);
    void applyMerge(const doc::Texts &ours, const doc::Texts &merged, doc::Snapshot snapshot);
    [[nodiscard]] std::optional<project::Target> target() const;
    void setState(const QString &state);
    void refreshStatus();
    [[nodiscard]] QString sessionLabel() const;
    template <typename Work, typename Done> void runGit(Work work, Done done);

    project::Project &project_;
    LiveSession &session_;
    QTimer autosave_;
    QTimer quiet_;
    doc::Snapshot since_;
    QByteArray liveTip_;
    QByteArray autosavedState_;
    bool busy_{false};
    bool squashAgain_{false};
    QString state_;
    std::map<QString, QString> pushMessages_;
    QTimer statusTimer_;
    QString status_{QStringLiteral("local")};
    QString statusText_;
    QStringList unpushedAuthors_;
    QString autosavedAt_;
    QString lastPushedAt_;
    bool failed_{false};
    int conflictCount_{0};
    QString remoteNote_;
};

// Runs work on a pool thread and done with its result back on this object's thread, unless
// the scribe is gone by then.
template <typename Work, typename Done> void Scribe::runGit(Work work, Done done) {
    busy_ = true;
    emit changed();
    QPointer<Scribe> self(this);
    QThreadPool::globalInstance()->start(
        [self, work = std::move(work), done = std::move(done)]() mutable {
            auto result = work();
            QMetaObject::invokeMethod(
                QCoreApplication::instance(),
                [self, done = std::move(done), result = std::move(result)]() mutable {
                    if (!self)
                        return;
                    self->busy_ = false;
                    done(std::move(result));
                    emit self->changed();
                },
                Qt::QueuedConnection);
        });
}

} // namespace peertype::session
