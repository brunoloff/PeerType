// Workspace: settings, outline and search, recent projects, cloning and joining, and the
// preview of past commits.
#include "project/async.hpp"
#include "project/file_tree.hpp"
#include "project/folder_files.hpp"
#include "project/history.hpp"
#include "project/publish.hpp"
#include "text/outline.hpp"
#include "ui/workspace.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace peertype::ui {
namespace {

QString kindName(text::OutlineEntry::Kind kind) {
    switch (kind) {
    case text::OutlineEntry::Kind::Figure:
        return QStringLiteral("figure");
    case text::OutlineEntry::Kind::Label:
        return QStringLiteral("label");
    case text::OutlineEntry::Kind::Heading:
        break;
    }
    return QStringLiteral("heading");
}

// The last part of a repository's address, without ".git": "vpvsvnp".
QString nameOf(const QString &url) {
    QString name = url.section(QRegularExpression(QStringLiteral("[/:]")), -1);
    if (name.endsWith(QStringLiteral(".git")))
        name.chop(4);
    return name;
}

} // namespace

void Workspace::applySettings() {
    const project::Settings &s = settings_->values();
    scribe_->setIntervals(std::chrono::seconds(s.autosaveSeconds),
                          std::chrono::seconds(s.quietSeconds));
    me_ = localMe_;
    if (!s.name.isEmpty())
        me_.name = s.name;
    if (!s.email.isEmpty())
        me_.email = s.email;
    settings_->setIdentity(me_.name, me_.email);
    carets_->setMyName(me_.name);
    try {
        session_->setNetwork(session::defaultNetwork({s.bootstrap, s.discovery, s.stun, s.turn}));
    } catch (const std::invalid_argument &error) {
        showMessage(QStringLiteral("Network settings: ") + QString::fromUtf8(error.what()));
    }
}

QString Workspace::branch() const {
    const auto &repository = project_->repository();
    return repository ? repository->currentBranch().value_or(QString()) : QString();
}

QString Workspace::repositoryName() const {
    const auto &repository = project_->repository();
    return repository ? QFileInfo(repository->root()).fileName() : title();
}

int Workspace::errorCount() const {
    return static_cast<int>(
        std::count_if(diagnostics_.begin(), diagnostics_.end(), [](const QVariant &d) {
            return d.toMap().value(QStringLiteral("error")).toBool();
        }));
}

// The outline is worked out away from the interface (long texts take a while); a later request
// supersedes one still under way.
void Workspace::refreshOutline() {
    const int request = ++outlineRequest_;
    project::runAsync(
        this,
        [texts = project_->doc().texts(), main = project_->mainFile()] {
            return text::outlineOf(texts, main);
        },
        [this, request](std::vector<text::OutlineEntry> entries) {
            if (request == outlineRequest_)
                showOutline(entries);
        });
}

void Workspace::showOutline(const std::vector<text::OutlineEntry> &entries) {
    std::vector<QVariantList> people(entries.size());
    std::vector<int> errors(entries.size(), 0);
    for (const QVariant &cursor : session_->cursors()) {
        const QVariantMap c = cursor.toMap();
        const int section = text::sectionAt(entries, c.value(QStringLiteral("path")).toString(),
                                            c.value(QStringLiteral("position")).toInt());
        if (section >= 0)
            people[static_cast<std::size_t>(section)].append(c.value(QStringLiteral("color")));
    }
    for (const QVariant &diagnostic : diagnostics_) {
        const QVariantMap d = diagnostic.toMap();
        const int section = text::sectionAt(entries, d.value(QStringLiteral("path")).toString(),
                                            d.value(QStringLiteral("start")).toInt());
        if (section >= 0 && d.value(QStringLiteral("error")).toBool())
            ++errors[static_cast<std::size_t>(section)];
    }
    outline_.clear();
    for (std::size_t i = 0; i < entries.size(); ++i)
        outline_.append(
            QVariantMap{{QStringLiteral("kind"), kindName(entries[i].kind)},
                        {QStringLiteral("path"), entries[i].path},
                        {QStringLiteral("position"), static_cast<int>(entries[i].position)},
                        {QStringLiteral("line"), entries[i].line},
                        {QStringLiteral("level"), entries[i].level},
                        {QStringLiteral("text"), entries[i].text},
                        {QStringLiteral("people"), people[i]},
                        {QStringLiteral("errors"), errors[i]}});
    emit outlineChanged();
}

QVariantList Workspace::search(const QString &query, const QString &first) const {
    QVariantList hits;
    for (const text::SearchHit &hit : text::search(project_->doc().texts(), query, 200, first))
        hits.append(QVariantMap{{QStringLiteral("path"), hit.path},
                                {QStringLiteral("position"), static_cast<int>(hit.position)},
                                {QStringLiteral("line"), hit.line},
                                {QStringLiteral("preview"), hit.preview},
                                {QStringLiteral("matchStart"), static_cast<int>(hit.matchStart)},
                                {QStringLiteral("matchLength"), static_cast<int>(query.size())}});
    return hits;
}

QVariantList Workspace::recents() const {
    QVariantList list;
    for (const project::RecentProject &recent : project::loadRecents(dataFolder_)) {
        if (!QFileInfo(recent.path).isDir())
            continue;
        const auto repository = git::Repository::find(recent.path);
        QString detail = QStringLiteral("Saves to folder only");
        QString branchName;
        if (repository) {
            branchName = repository->currentBranch().value_or(QStringLiteral("detached"));
            const auto last = repository->log(QStringLiteral("HEAD"), 1);
            detail = last.empty() ? QStringLiteral("no commits yet")
                                  : QStringLiteral("last commit ") +
                                        project::timeLabel(last.front().commitTime,
                                                           QDateTime::currentDateTime());
        }
        list.append(
            QVariantMap{{QStringLiteral("path"), recent.path},
                        {QStringLiteral("name"), QFileInfo(recent.path).fileName()},
                        {QStringLiteral("shown"),
                         recent.path.startsWith(QDir::homePath() + QLatin1Char('/'))
                             ? QStringLiteral("~/") + QDir::home().relativeFilePath(recent.path)
                             : recent.path},
                        {QStringLiteral("branch"), branchName},
                        {QStringLiteral("detail"), detail},
                        {QStringLiteral("repository"), repository.has_value()},
                        {QStringLiteral("shared"), session::savedSecret(recent.path).has_value()}});
    }
    return list;
}

void Workspace::forgetRecent(const QString &path) {
    project::forgetRecent(dataFolder_, path);
    emit recentsChanged();
}

void Workspace::setBusy(const QString &message) {
    busyMessage_ = message;
    emit busyChanged();
}

QString Workspace::defaultCloneFolder(const QString &urlOrCode) const {
    const auto invite = session::parseInvite(urlOrCode);
    const QString url = invite ? invite->repository : urlOrCode;
    const QString name = nameOf(url).isEmpty() ? QStringLiteral("project") : nameOf(url);
    return QDir::home().filePath(QStringLiteral("PeerType/") + name);
}

void Workspace::cloneAndOpen(const QString &url, const QString &folder, const QString &code) {
    setBusy(QStringLiteral("Cloning %1…").arg(nameOf(url)));
    const QString target =
        folder.startsWith(QStringLiteral("~/")) ? QDir::home().filePath(folder.mid(2)) : folder;
    project::runAsync(
        this,
        [url, target]() -> QString {
            try {
                git::Repository::clone(url, target);
                return {};
            } catch (const std::exception &error) {
                return QString::fromUtf8(error.what());
            }
        },
        [this, target, code](const QString &error) {
            setBusy({});
            if (!error.isEmpty())
                return showMessage(QStringLiteral("Could not clone: ") + error);
            if (openFolder(target) && !code.isEmpty())
                session_->join(code);
        });
}

bool Workspace::joinWithCode(const QString &code, const QString &folder) {
    const auto invite = session::parseInvite(code);
    if (!invite) {
        showMessage(QStringLiteral("That isn't a PeerType invite code. Ask for a new one."));
        return false;
    }
    const QString target =
        folder.startsWith(QStringLiteral("~/")) ? QDir::home().filePath(folder.mid(2)) : folder;
    if (QDir(target).exists() && !QDir(target).isEmpty()) {
        if (openFolder(target))
            session_->join(code);
        return true;
    }
    if (invite->repository.isEmpty()) {
        showMessage(QStringLiteral("This code doesn't name a repository. Choose a clone of it."));
        return false;
    }
    cloneAndOpen(invite->repository, target, code);
    return true;
}

QString Workspace::describeBase(const QString &base) const {
    const QByteArray ours = project_->doc().base();
    const auto &repository = project_->repository();
    if (base.toLatin1() == ours || !repository)
        return {};
    const QString shortBase = base.left(7);
    if (!repository->resolve(base))
        return QStringLiteral("On commit %1, which you don't have · pull to join in")
            .arg(shortBase);
    const int behind = repository->countAhead(base.toLatin1(), ours);
    const int ahead = repository->countAhead(ours, base.toLatin1());
    if (ahead > 0)
        return QStringLiteral("On commit %1, %2 ahead · pull to join in").arg(shortBase).arg(ahead);
    return QStringLiteral("On commit %1, %2 behind · they need to pull").arg(shortBase).arg(behind);
}

void Workspace::previewCommit(const QString &hash) {
    const auto &repository = project_->repository();
    if (!repository)
        return;
    if (!pastCompiler_) {
        pastCompiler_ =
            std::make_unique<typst::Compiler>(worldOptions(dataFolder_, settings_->values()));
        connect(pastCompiler_.get(), &typst::Compiler::compiled, this,
                [this](const std::shared_ptr<typst::Result> &result) {
                    if (previewing_.isEmpty() || result->pages().empty())
                        return;
                    pageSource_->add(result);
                    pages_.setPages(result->pages());
                });
    }
    // The commit's files are read off the interface thread (a whole project can take a while);
    // they go to the compiler if this commit is still the one shown by then.
    const project::Target target{*repository, project_->prefix(), {}, {}, {}, {}};
    project::runAsync(
        this, [target, commit = hash.toLatin1()] { return project::filesAt(target, commit); },
        [this, hash](const project::Binaries &files) {
            if (previewing_ != hash || !pastCompiler_)
                return;
            for (const auto &[path, bytes] : files) {
                if (path.endsWith(QStringLiteral(".typ")))
                    pastCompiler_->setText(path, QString::fromUtf8(bytes));
                else
                    pastCompiler_->setBytes(path, bytes);
            }
            pastCompiler_->setMain(project_->mainFile());
            pastCompiler_->requestCompile();
        });
    previewing_ = hash;
    carets_->setResult(nullptr); // the cursors are in today's text
    emit previewingChanged();
}

void Workspace::exitPreview() {
    if (previewing_.isEmpty())
        return;
    previewing_.clear();
    pastCompiler_.reset(); // files of the next preview start from nothing
    pages_.setPages(latest_ ? latest_->pages() : std::vector<typst::PageInfo>());
    carets_->setResult(latest_);
    emit previewingChanged();
}

bool Workspace::newFolder(const QString &path) {
    const QString folder = path.trimmed().remove(QRegularExpression(QStringLiteral("/+$")));
    const QDir root(project_->folder());
    if (!isOpen() || !project::isProjectPath(folder) || root.exists(folder) ||
        !root.mkpath(folder)) {
        showMessage(QStringLiteral("“%1” cannot be made: it exists already, or is not a folder "
                                   "inside the project.")
                        .arg(folder));
        return false;
    }
    newFolders_.append(folder);
    emit filesChanged();
    return true;
}

QVariantList Workspace::fileTree(const QStringList &collapsed) const {
    QVariantList rows;
    if (!isOpen())
        return rows;
    const QSet<QString> closed(collapsed.begin(), collapsed.end());
    for (const project::TreeRow &row :
         project::fileTree(files() + otherFiles(), newFolders_, closed))
        rows.append(QVariantMap{{QStringLiteral("path"), row.path},
                                {QStringLiteral("name"), row.name},
                                {QStringLiteral("depth"), row.depth},
                                {QStringLiteral("folder"), row.folder},
                                {QStringLiteral("open"), row.open}});
    return rows;
}

bool Workspace::compileUses(const QString &path) const { return !latest_ || latest_->uses(path); }

QString Workspace::startupScreen() const { return qEnvironmentVariable("PEERTYPE_SCREEN"); }

QString Workspace::startupJoinCode() const { return qEnvironmentVariable("PEERTYPE_JOIN"); }

QString Workspace::importImage(const QUrl &file) {
    const QString source = file.toLocalFile();
    QFile in(source);
    if (!isOpen() || !in.open(QIODevice::ReadOnly)) {
        showMessage(QStringLiteral("Could not read %1.").arg(source));
        return {};
    }
    const QByteArray bytes = in.readAll();
    const QDir folder(project_->folder());
    QString path = folder.relativeFilePath(QFileInfo(source).canonicalFilePath());
    if (path.startsWith(QStringLiteral("../"))) { // outside the project: a copy in images/
        const QFileInfo info(source);
        path = QStringLiteral("images/") + info.fileName();
        for (int n = 2; QFileInfo::exists(folder.filePath(path)); ++n)
            path = QStringLiteral("images/%1-%2.%3")
                       .arg(info.completeBaseName())
                       .arg(n)
                       .arg(info.suffix());
    }
    if (!project_->addBinary(path, bytes)) {
        showMessage(QStringLiteral("Could not add %1 to the project.").arg(path));
        return {};
    }
    return path;
}

} // namespace peertype::ui
