// The scribe's commits: autosaves, squashes (merging with the remote when it moved on), and
// following another scribe's pushes.
#include "session/scribe.hpp"

#include <QDateTime>

#include <utility>

namespace peertype::session {
namespace {

QString clock() { return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")); }

// Whether the work finished or failed, for jobs that only report that.
struct Done {
    QByteArray commit;
    QString error;
};

} // namespace

void Scribe::autosave() {
    try {
        project_.save(); // every device keeps its folder up to date
    } catch (const std::exception &error) {
        setState(QString::fromUtf8(error.what()));
    }
    const std::optional<project::Target> where = target();
    const QByteArray state = project_.doc().stateVector();
    if (!isScribe() || busy_ || !where || state == autosavedState_)
        return;
    const doc::Texts texts = project_.doc().texts();
    const std::vector<doc::Author> authors = doc::changedAuthors(project_.doc(), since_);
    const doc::Snapshot snapshot = project_.doc().snapshot();
    const QByteArray parent = liveTip_;
    runGit(
        [where = *where, parent, texts, authors]() -> Done {
            try {
                const git::Repository &repository = where.repository;
                const bool continues =
                    !parent.isEmpty() && repository.resolve(QString::fromLatin1(parent)) &&
                    (where.base.isEmpty() || repository.isAncestor(where.base, parent));
                const QByteArray commit = project::commitAutosave(
                    where, continues ? parent : QByteArray(), texts, authors, repository.user());
                project::publishLive(where, commit);
                return {commit, {}};
            } catch (const std::exception &error) {
                return {{}, QString::fromUtf8(error.what())};
            }
        },
        [this, state, snapshot, where = *where](const Done &done) {
            if (!done.error.isEmpty())
                return setState(QStringLiteral("Autosave failed: ") + done.error);
            liveTip_ = done.commit;
            autosavedState_ = state;
            autosavedAt_ = clock();
            session_.broadcast(RepoPushed{done.commit, project::liveRef(where.branch),
                                          doc::encodeSnapshot(snapshot), false});
            setState(QStringLiteral("Autosaved at %1").arg(clock()));
        });
}

void Scribe::squash() {
    if (!isScribe())
        return;
    if (busy_) {
        squashAgain_ = true;
        return;
    }
    squashAgain_ = false;
    quiet_.stop();
    refreshStatus();
    if (conflictCount_ > 0) {
        setState(QStringLiteral("Resolve the conflicts to push"));
        autosave();
        return;
    }
    const std::optional<project::Target> where = target();
    const std::vector<doc::Stage> stages = doc::attributedStages(project_.doc(), since_);
    const doc::Snapshot snapshot = project_.doc().snapshot();
    if (!where || stages.empty()) {
        autosave();
        return;
    }
    setState(QStringLiteral("Pushing…"));
    const std::map<QString, QString> messages = std::exchange(pushMessages_, {});
    runGit(
        [where = *where, stages, messages, label = sessionLabel()]() -> Squashed {
            try {
                project::Target t = where;
                const git::Signature me = t.repository.user();
                if (!t.base.isEmpty())
                    t.baseTexts = project::textsAt(t, t.base);
                const QByteArray tip = project::commitStages(t, stages, me, messages);
                const project::PublishOutcome outcome = project::publish(t, tip);
                if (outcome.status == project::PublishStatus::Pushed) {
                    project::publishLive(t, tip);
                    return {tip, false, false, {}, {}, {}};
                }
                const project::MergeResult merge =
                    project::mergeWithRemote(t, tip, outcome.remoteTip, me, label);
                project::Target onRemote = t;
                onRemote.base = outcome.remoteTip;
                if (project::publish(onRemote, merge.commit).status !=
                    project::PublishStatus::Pushed)
                    return {{}, false, false, {}, {}, QStringLiteral("the remote kept moving")};
                project::publishLive(t, merge.commit);
                return {merge.commit, true, merge.conflicts, stages.back().texts, merge.texts, {}};
            } catch (const std::exception &error) {
                return {{}, false, false, {}, {}, QString::fromUtf8(error.what())};
            }
        },
        [this, snapshot](const Squashed &result) { finishSquash(result, snapshot); });
}

void Scribe::finishSquash(const Squashed &result, const doc::Snapshot &snapshot) {
    failed_ = !result.error.isEmpty();
    if (failed_) {
        setState(QStringLiteral("Push failed: ") + result.error);
    } else {
        lastPushedAt_ = clock();
        remoteNote_.clear();
        emit remoteNoteChanged();
        if (result.mergedWithRemote)
            applyMerge(result.ours, result.mergedTexts, snapshot);
        else
            since_ = snapshot;
        liveTip_ = result.commit;
        autosavedState_ = project_.doc().stateVector();
        project_.doc().setBase(result.commit);
        session_.sendSoon();
        const std::optional<project::Target> where = target();
        session_.broadcast(RepoPushed{
            result.commit, QStringLiteral("refs/heads/") + (where ? where->branch : QString()),
            doc::encodeSnapshot(since_), true});
        try {
            project_.save();
        } catch (const std::exception &error) {
            setState(QString::fromUtf8(error.what()));
        }
        setState(QStringLiteral("%1 %2 at %3")
                     .arg(result.conflicts ? QStringLiteral("Merged with conflicts, pushed")
                                           : QStringLiteral("Pushed"),
                          QString::fromLatin1(result.commit.left(7)), clock()));
        emit pushed(result.commit);
        project_.refreshAuthorship(result.commit);
    }
    refreshStatus();
    if (squashAgain_)
        squash();
}

void Scribe::followPush(const RepoPushed &pushed) {
    if (!pushed.squashed) {
        liveTip_ = pushed.commit;
        autosavedState_ = project_.doc().stateVector();
        return;
    }
    if (const std::optional<doc::Snapshot> snapshot = doc::decodeSnapshot(pushed.snapshot))
        since_ = *snapshot;
    liveTip_ = pushed.commit;
    const std::optional<project::Target> where = target();
    if (!where)
        return;
    runGit(
        [where = *where, commit = pushed.commit]() -> Done {
            try {
                return {commit, project::fastForward(where, commit)
                                    ? QString()
                                    : QStringLiteral("the local branch moved elsewhere")};
            } catch (const std::exception &error) {
                return {commit, QString::fromUtf8(error.what())};
            }
        },
        [this](const Done &done) {
            lastPushedAt_ = clock();
            project_.refreshAuthorship(done.commit);
            try {
                project_.save();
            } catch (const std::exception &error) {
                setState(QString::fromUtf8(error.what()));
            }
            setState(done.error.isEmpty()
                         ? QStringLiteral("%1 pushed %2 at %3")
                               .arg(scribeName(), QString::fromLatin1(done.commit.left(7)), clock())
                         : QStringLiteral("Could not follow the push: ") + done.error);
            emit this->pushed(done.commit);
        });
}

} // namespace peertype::session
