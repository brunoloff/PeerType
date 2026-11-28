#include "ui/workspace.hpp"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>

namespace peertype::ui {
namespace {

Workspace *instance = nullptr;

QString localPath(const QString &folderOrUrl) {
    const QUrl url(folderOrUrl);
    return url.isLocalFile() ? url.toLocalFile() : folderOrUrl;
}

// Line and column (both from 1) of a UTF-16 position.
std::pair<int, int> lineColumn(const QString &text, qsizetype position) {
    const QStringView before = QStringView(text).left(std::min(position, text.size()));
    const auto line = static_cast<int>(before.count(QLatin1Char('\n'))) + 1;
    const auto column = static_cast<int>(before.size() - before.lastIndexOf(QLatin1Char('\n')));
    return {line, column};
}

} // namespace

typst::WorldOptions worldOptions(const QString &dataFolder, const project::Settings &settings) {
    return {settings.systemFonts, QDir(dataFolder).filePath(QStringLiteral("packages")),
            settings.allowDownloads};
}

Workspace::Workspace(const QString &dataFolder, const session::DeviceKeys &keys, QObject *parent)
    : QObject(parent), settings_(std::make_unique<AppSettings>(
                           dataFolder, QString::fromLatin1(keys.signingPublic.toHex()))),
      dataFolder_(dataFolder) {
    project_ = std::make_unique<project::Project>(worldOptions(dataFolder, settings_->values()));
    session_ = std::make_unique<session::LiveSession>(*project_, keys);
    scribe_ = std::make_unique<session::Scribe>(*project_, *session_);
    history_ = std::make_unique<HistoryModel>(*project_);
    carets_ = std::make_unique<PageCarets>(*session_);
    updater_ = std::make_unique<update::Updater>(QStringLiteral(PEERTYPE_VERSION));
    if (qEnvironmentVariable("PEERTYPE_NETWORK") != QStringLiteral("off"))
        QTimer::singleShot(0, updater_.get(), &update::Updater::check); // once the window is up
    localMe_ = session::localPerson(keys);
    applySettings();
    connect(settings_.get(), &AppSettings::changed, this, &Workspace::applySettings);
    connect(scribe_.get(), &session::Scribe::pushed, history_.get(), &HistoryModel::refresh);
    outlineTimer_.setSingleShot(true);
    outlineTimer_.setInterval(400);
    connect(&outlineTimer_, &QTimer::timeout, this, &Workspace::refreshOutline);
    connect(project_.get(), &project::Project::authorshipChanged, &outlineTimer_,
            qOverload<>(&QTimer::start));
    connect(session_.get(), &session::LiveSession::cursorsChanged, &outlineTimer_,
            qOverload<>(&QTimer::start));
    connect(&project_->compiler(), &typst::Compiler::compiled, this, &Workspace::takeResult);
    connect(&project_->compiler(), &typst::Compiler::engineFailed, this, &Workspace::showMessage);
    connect(project_.get(), &project::Project::filesChanged, this, &Workspace::filesChanged);
    connect(project_.get(), &project::Project::unsavedChanged, this, &Workspace::unsavedChanged);
}

Workspace::~Workspace() {
    if (instance == this)
        instance = nullptr;
}

Workspace *Workspace::create(QQmlEngine *, QJSEngine *) {
    Q_ASSERT(instance != nullptr);
    // main() owns it; QML must not delete it.
    QJSEngine::setObjectOwnership(instance, QJSEngine::CppOwnership);
    return instance;
}

void Workspace::setInstance(Workspace *workspace) { instance = workspace; }

QString Workspace::title() const {
    return isOpen() ? QFileInfo(project_->folder()).fileName() : QStringLiteral("PeerType");
}

// Remembered for the folder, so that reopening it compiles the same file.
void Workspace::setMainFile(const QString &path) {
    const QString before = project_->mainFile();
    project_->setMainFile(path);
    if (project_->mainFile() != before) { // another file's pages are no use any more
        latest_.reset();
        pages_.setPages({});
        carets_->setResult(nullptr);
    }
    if (project_->mainFile() == path) {
        try {
            project::saveMainFile(dataFolder_, project_->folder(), path);
        } catch (const std::exception &error) {
            showMessage(QString::fromUtf8(error.what()));
        }
    }
    emit filesChanged();
}

bool Workspace::openFolder(const QString &folderOrUrl) {
    session_->leave();
    exitPreview();
    try {
        // The main file chosen last time, if it is still there, from the first compile on.
        const QString folder = QFileInfo(localPath(folderOrUrl)).canonicalFilePath();
        project_->open(localPath(folderOrUrl), me_, project::loadMainFile(dataFolder_, folder));
    } catch (const std::exception &error) {
        showMessage(QString::fromUtf8(error.what()));
        return false;
    }
    latest_.reset();
    pages_.setPages({});
    carets_->setResult(nullptr);
    diagnostics_.clear();
    newFolders_.clear(); // the last project's
    compileStatus_ = QStringLiteral("Compiling…");
    project::rememberRecent(dataFolder_, project_->folder(), QDateTime::currentSecsSinceEpoch());
    refreshOutline();
    emit recentsChanged();
    emit opened();
    emit compiled();
    return true;
}

void Workspace::showingPages(int first, int last) {
    if (first < 0 || last < 0)
        return;
    pageSource_->setVisible(static_cast<std::size_t>(first), static_cast<std::size_t>(last));
}

bool Workspace::newFile(const QString &path) {
    const QString trimmed = path.trimmed();
    const QString name =
        trimmed.contains(QLatin1Char('.')) ? trimmed : trimmed + QStringLiteral(".typ");
    if (project_->addFile(name, {}))
        return true;
    showMessage(QStringLiteral("“%1” cannot be added: it exists already, or is not a text file "
                               "inside the project.")
                    .arg(name));
    return false;
}

void Workspace::saveAndPush() {
    if (save())
        scribe_->saveAndPush();
}

void Workspace::saveAndPushWith(const QVariantMap &messages) {
    if (save())
        scribe_->saveAndPush(messages);
}

QStringList Workspace::otherFiles() const {
    QStringList others;
    for (const auto &[path, bytes] : project_->binaries())
        others << path;
    return others;
}

void Workspace::finish(std::chrono::milliseconds timeout) {
    if (!isOpen())
        return;
    save();
    if (!settings_->values().pushOnQuit)
        return;
    const auto covered = [this] {
        return !scribe_->busy() && doc::attributedStages(project_->doc(), scribe_->since()).empty();
    };
    if (covered() || !scribe_->scribeDevice())
        return;
    QEventLoop wait;
    QTimer limit;
    limit.setSingleShot(true);
    connect(&limit, &QTimer::timeout, &wait, &QEventLoop::quit);
    connect(scribe_.get(), &session::Scribe::pushed, &wait, &QEventLoop::quit);
    limit.start(timeout);
    scribe_->saveAndPush();
    wait.exec();
}

bool Workspace::removeFile(const QString &path) { return project_->removeFile(path); }

bool Workspace::save() {
    try {
        project_->save();
        return true;
    } catch (const std::exception &error) {
        showMessage(QString::fromUtf8(error.what()));
        return false;
    }
}

void Workspace::exportPdf(const QUrl &file) {
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    project_->compiler().withWorld(
        [](typst::World &world, const typst::Result *latest) -> std::optional<QByteArray> {
            return latest == nullptr ? std::nullopt : world.pdf(*latest);
        },
        [this, path](std::optional<QByteArray> pdf) {
            QSaveFile out(path);
            if (!pdf)
                showMessage(QStringLiteral("The document has errors; fix them to export a PDF."));
            else if (!out.open(QIODevice::WriteOnly) || out.write(*pdf) < 0 || !out.commit())
                showMessage(QStringLiteral("Could not write %1: %2").arg(path, out.errorString()));
        });
}

// On text, its place; elsewhere (a figure, a shape) Typst's jump to what made it, or failing
// that the nearest text.
void Workspace::jumpFromClick(int page, double x, double y) {
    const std::shared_ptr<typst::Result> result = latest_;
    if (!result || page < 0)
        return;
    const auto nearest = result->positionAt(static_cast<std::size_t>(page), x, y);
    if (nearest && nearest->exact) {
        emit clickedTo(nearest->path, static_cast<int>(nearest->position));
        return;
    }
    project_->compiler().withWorld(
        [result, page, x, y](typst::World &world, const typst::Result *) {
            return world.jumpFromClick(*result, static_cast<std::size_t>(page), x, y);
        },
        [this, nearest](std::optional<typst::SourcePosition> target) {
            if (target)
                emit clickedTo(target->path, static_cast<int>(target->position));
            else if (nearest)
                emit clickedTo(nearest->path, static_cast<int>(nearest->position));
        });
}

void Workspace::complete(const QString &path, int position, bool explicitRequest) {
    project_->compiler().withWorld(
        [path, position, explicitRequest](typst::World &world, const typst::Result *latest) {
            return world.complete(latest, path, position, explicitRequest);
        },
        [this, path, position](const typst::Completions &completions) {
            QVariantList items;
            for (const typst::Completion &item : completions.items)
                items.append(QVariantMap{{QStringLiteral("label"), item.label},
                                         {QStringLiteral("apply"), item.apply},
                                         {QStringLiteral("detail"), item.detail},
                                         {QStringLiteral("kind"), item.kind}});
            emit completionsReady(path, position, static_cast<int>(completions.from), items);
        });
}

void Workspace::dismissMessage() { showMessage({}); }

void Workspace::copyToClipboard(const QString &text) {
    QGuiApplication::clipboard()->setText(text);
}

void Workspace::showMessage(const QString &text) {
    message_ = text;
    emit messageChanged();
}

QVariantMap Workspace::describe(const typst::Diagnostic &diagnostic) const {
    const QString text = project_->doc().text(diagnostic.path).value_or(QString());
    const auto [line, column] = lineColumn(text, diagnostic.start);
    return {{QStringLiteral("error"), diagnostic.error},
            {QStringLiteral("message"), diagnostic.message},
            {QStringLiteral("hints"), diagnostic.hints},
            {QStringLiteral("path"), diagnostic.path},
            {QStringLiteral("start"), static_cast<int>(diagnostic.start)},
            {QStringLiteral("end"), static_cast<int>(diagnostic.end)},
            {QStringLiteral("line"), line},
            {QStringLiteral("column"), column}};
}

void Workspace::takeResult(const std::shared_ptr<typst::Result> &result, qint64 milliseconds) {
    // A compile of the file that was main before a change (it was already under way).
    if (result->mainFile() != project_->mainFile())
        return;
    diagnostics_.clear();
    for (const typst::Diagnostic &diagnostic : result->diagnostics())
        diagnostics_.append(describe(diagnostic));
    // A failed compile keeps the last pages in the preview, so it does not flash empty.
    if (!result->pages().empty()) {
        latest_ = result;
        pageSource_->add(result);
        if (previewing_.isEmpty()) { // a past commit's pages stay until the preview ends
            pages_.setPages(result->pages());
            carets_->setResult(result);
        }
    }
    compileStatus_ = result->failed() ? QStringLiteral("Errors")
                                      : QStringLiteral("Compiled in %1 ms").arg(milliseconds);
    lastCompileMs_ = milliseconds;
    emit compiled();
    outlineTimer_.start(); // errors per section
}

} // namespace peertype::ui
