// The scribe as the interface shows it: the badge's status, the push preview, and news from
// the remote.
#include "project/async.hpp"
#include "session/scribe.hpp"
#include "text/conflicts.hpp"
#include "text/line_diff.hpp"

#include <QVariantMap>

namespace peertype::session {

QString Scribe::sessionLabel() const {
    QStringList names;
    for (const doc::Author &author : doc::changedAuthors(project_.doc(), since_))
        names << author.name;
    return names.isEmpty()
               ? QStringLiteral("This session")
               : QStringLiteral("This session (%1)").arg(names.join(QStringLiteral(", ")));
}

void Scribe::refreshStatus() {
    int conflicts = 0;
    for (const auto &[path, text] : project_.doc().texts())
        conflicts += static_cast<int>(text::findConflicts(text).size());
    unpushedAuthors_.clear();
    for (const doc::Author &author : doc::changedAuthors(project_.doc(), since_))
        unpushedAuthors_ << author.name;
    conflictCount_ = conflicts;
    if (!target()) {
        status_ = QStringLiteral("local");
        statusText_ = project_.unsaved() ? QStringLiteral("Not saved") : QStringLiteral("Saved");
    } else if (conflicts > 0) {
        status_ = QStringLiteral("conflicts");
        statusText_ = conflicts == 1 ? QStringLiteral("1 conflict")
                                     : QStringLiteral("%1 conflicts").arg(conflicts);
    } else if (busy_) {
        status_ = QStringLiteral("pushing");
        statusText_ = QStringLiteral("Pushing…");
    } else if (failed_) {
        status_ = QStringLiteral("failed");
        statusText_ = QStringLiteral("Push failed");
    } else if (!unpushedAuthors_.isEmpty()) {
        status_ = autosavedAt_.isEmpty() ? QStringLiteral("unpushed") : QStringLiteral("autosaved");
        statusText_ = autosavedAt_.isEmpty() ? QStringLiteral("Not pushed")
                                             : QStringLiteral("Autosaved ") + autosavedAt_;
    } else {
        status_ = QStringLiteral("pushed");
        statusText_ = lastPushedAt_.isEmpty() ? QStringLiteral("Up to date")
                                              : QStringLiteral("Pushed ") + lastPushedAt_;
    }
    emit statusChanged();
}

QVariantList Scribe::pushPreview() const {
    QVariantList preview;
    const std::vector<doc::Stage> stages = doc::attributedStages(project_.doc(), since_);
    doc::Texts previous =
        stages.empty() ? doc::Texts() : doc::textsAtSnapshot(project_.doc(), since_);
    for (const doc::Stage &stage : stages) {
        QStringList files;
        int added = 0;
        int removed = 0;
        for (const doc::FileChange &change : doc::differences(previous, stage.texts)) {
            files << change.path;
            const auto old = previous.find(change.path);
            const auto now = stage.texts.find(change.path);
            const text::DiffCounts counts =
                text::countChanges(old == previous.end() ? QString() : old->second,
                                   now == stage.texts.end() ? QString() : now->second);
            added += counts.added;
            removed += counts.removed;
        }
        const auto given =
            pushMessages_.find(project::authorKey(stage.author.name, stage.author.email));
        preview.append(QVariantMap{
            {QStringLiteral("name"), stage.author.name},
            {QStringLiteral("email"), stage.author.email},
            {QStringLiteral("key"), project::authorKey(stage.author.name, stage.author.email)},
            {QStringLiteral("color"), project::personColor(stage.author.name, stage.author.email)},
            {QStringLiteral("files"), files.join(QStringLiteral(", "))},
            {QStringLiteral("added"), added},
            {QStringLiteral("removed"), removed},
            {QStringLiteral("message"), given != pushMessages_.end()
                                            ? given->second
                                            : project::defaultMessage(previous, stage.texts)}});
        previous = stage.texts;
    }
    return preview;
}

void Scribe::checkRemote() {
    const std::optional<project::Target> where = target();
    if (!where)
        return;
    project::runAsync(
        this,
        [where = *where]() {
            try {
                return project::checkRemote(where);
            } catch (const std::exception &) {
                return project::RemoteNews{}; // offline: nothing to say
            }
        },
        [this, where = *where](const project::RemoteNews &news) {
            remoteNote_ =
                news.commits == 0
                    ? QString()
                    : QStringLiteral("%1/%2 has %3 new %4 from %5; %6 will be merged first.")
                          .arg(where.remote, where.branch)
                          .arg(news.commits)
                          .arg(news.commits == 1 ? QStringLiteral("commit")
                                                 : QStringLiteral("commits"),
                               news.authors.join(QStringLiteral(", ")),
                               news.commits == 1 ? QStringLiteral("it") : QStringLiteral("they"));
            emit remoteNoteChanged();
        });
}

} // namespace peertype::session
