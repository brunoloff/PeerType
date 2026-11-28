#pragma once

#include "project/project.hpp"
#include "session/live_session.hpp"
#include "session/scribe.hpp"
#include "text/outline.hpp"
#include "ui/app_settings.hpp"
#include "ui/history_model.hpp"
#include "ui/page_carets.hpp"
#include "ui/page_images.hpp"
#include "ui/page_model.hpp"
#include "ui/updater.hpp"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QQmlEngine;
class QJSEngine;

namespace peertype::ui {

// The Typst engine's options from the settings: fonts, and packages cached in the data folder.
[[nodiscard]] typst::WorldOptions worldOptions(const QString &dataFolder,
                                               const project::Settings &settings);

// The open project, for the interface: its files, the preview's pages, the diagnostics, and
// what can be done with them. One per application (Workspace in QML).
class Workspace : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool isOpen READ isOpen NOTIFY opened)
    Q_PROPERTY(QString folder READ folder NOTIFY opened)
    Q_PROPERTY(QString title READ title NOTIFY opened)
    Q_PROPERTY(QStringList files READ files NOTIFY filesChanged)
    // Files that are not edited as text (images, fonts), for the file list.
    Q_PROPERTY(QStringList otherFiles READ otherFiles NOTIFY filesChanged)
    Q_PROPERTY(QString mainFile READ mainFile WRITE setMainFile NOTIFY filesChanged)
    Q_PROPERTY(QVariantList diagnostics READ diagnostics NOTIFY compiled)
    Q_PROPERTY(QString compileStatus READ compileStatus NOTIFY compiled)
    Q_PROPERTY(PageModel *pages READ pages CONSTANT)
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY unsavedChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(peertype::session::LiveSession *session READ session CONSTANT)
    Q_PROPERTY(peertype::session::Scribe *scribe READ scribe CONSTANT)
    Q_PROPERTY(peertype::ui::HistoryModel *history READ history CONSTANT)
    Q_PROPERTY(peertype::ui::PageCarets *carets READ carets CONSTANT)
    // This version, and newer ones from the project's releases (installed in place for an
    // AppImage).
    Q_PROPERTY(peertype::update::Updater *updater READ updater CONSTANT)
    Q_PROPERTY(peertype::ui::AppSettings *settings READ settings CONSTANT)
    Q_PROPERTY(QString branch READ branch NOTIFY opened)
    Q_PROPERTY(QString repositoryName READ repositoryName NOTIFY opened)
    Q_PROPERTY(QVariantList outline READ outline NOTIFY outlineChanged)
    Q_PROPERTY(QVariantList recents READ recents NOTIFY recentsChanged)
    Q_PROPERTY(QString busyMessage READ busyMessage NOTIFY busyChanged)
    Q_PROPERTY(QString previewing READ previewing NOTIFY previewingChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY compiled)
    Q_PROPERTY(int compileMs READ compileMs NOTIFY compiled)

  public:
    // dataFolder holds the settings, recent projects, session secrets and package cache.
    Workspace(const QString &dataFolder, const session::DeviceKeys &keys,
              QObject *parent = nullptr);
    ~Workspace() override;

    // QML's instance: the one main() made.
    static Workspace *create(QQmlEngine *qml, QJSEngine *js);
    static void setInstance(Workspace *workspace);
    [[nodiscard]] std::shared_ptr<PageSource> pageSource() const { return pageSource_; }

    [[nodiscard]] project::Project &project() { return *project_; }

    [[nodiscard]] bool isOpen() const { return !project_->folder().isEmpty(); }
    [[nodiscard]] QString folder() const { return project_->folder(); }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QStringList files() const { return project_->paths(); }
    [[nodiscard]] QStringList otherFiles() const;
    [[nodiscard]] QString mainFile() const { return project_->mainFile(); }
    void setMainFile(const QString &path);
    [[nodiscard]] QVariantList diagnostics() const { return diagnostics_; }
    [[nodiscard]] QString compileStatus() const { return compileStatus_; }
    [[nodiscard]] PageModel *pages() { return &pages_; }
    [[nodiscard]] bool unsaved() const { return project_->unsaved(); }
    [[nodiscard]] QString message() const { return message_; }
    [[nodiscard]] session::LiveSession *session() { return session_.get(); }
    [[nodiscard]] session::Scribe *scribe() { return scribe_.get(); }
    [[nodiscard]] HistoryModel *history() { return history_.get(); }
    [[nodiscard]] PageCarets *carets() { return carets_.get(); }
    [[nodiscard]] update::Updater *updater() { return updater_.get(); }
    [[nodiscard]] AppSettings *settings() { return settings_.get(); }
    [[nodiscard]] QString branch() const;
    [[nodiscard]] QString repositoryName() const;
    [[nodiscard]] QVariantList outline() const { return outline_; }
    [[nodiscard]] QVariantList recents() const;
    [[nodiscard]] QString busyMessage() const { return busyMessage_; }
    [[nodiscard]] QString previewing() const { return previewing_; }
    [[nodiscard]] int errorCount() const;
    [[nodiscard]] int compileMs() const { return static_cast<int>(lastCompileMs_); }

    Q_INVOKABLE bool openFolder(const QString &folderOrUrl);
    // The preview's pages on screen now, so that they are drawn first.
    Q_INVOKABLE void showingPages(int first, int last);
    Q_INVOKABLE bool newFile(const QString &path);
    // A new folder in the project (made on disk; shown while empty, as git keeps no empty
    // folders). False, with a message, if the path is not a new folder inside the project.
    Q_INVOKABLE bool newFolder(const QString &path);
    // The Files panel's tree, without the contents of the folders in collapsed:
    // [{path, name, depth, folder, open}], folders first.
    Q_INVOKABLE QVariantList fileTree(const QStringList &collapsed) const;
    // Whether the latest compile read the file at path (true when there is no compile to ask:
    // nothing is known against it).
    Q_INVOKABLE bool compileUses(const QString &path) const;
    // A message for the person, shown as the workspace's own are.
    Q_INVOKABLE void notify(const QString &text) { showMessage(text); }
    // An image for a figure: its path in the project, copied into images/ when it is outside
    // the folder; "" (with a message) when it cannot be.
    Q_INVOKABLE QString importImage(const QUrl &file);
    Q_INVOKABLE bool removeFile(const QString &path);
    Q_INVOKABLE bool save();
    // Ctrl+S: saves to the folder, and has the scribe commit and push.
    Q_INVOKABLE void saveAndPush();
    // The same, with the commit messages the Save and push popover was given.
    Q_INVOKABLE void saveAndPushWith(const QVariantMap &messages);
    // Before quitting: saves, and gives the scribe up to `timeout` to push what is left.
    void finish(std::chrono::milliseconds timeout);
    Q_INVOKABLE void exportPdf(const QUrl &file);
    // A click on a page, in points from its top left: the editor is asked to show the source.
    Q_INVOKABLE void jumpFromClick(int page, double x, double y);
    // Asks for completions; they arrive through completionsReady.
    Q_INVOKABLE void complete(const QString &path, int position, bool explicitRequest);
    Q_INVOKABLE void dismissMessage();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    // Project-wide search: [{path, position, line, preview, matchStart, matchLength}], the
    // matches in the file `first` (the one being edited) first.
    Q_INVOKABLE QVariantList search(const QString &query, const QString &first = {}) const;
    // Clones a repository into folder and opens it; with an invite code, joins its session.
    Q_INVOKABLE void cloneAndOpen(const QString &url, const QString &folder,
                                  const QString &code = {});
    // Joins with an invite code: opens folder if it is a project, else clones the repository
    // the code names into it. False (with a message) if the code is not one.
    Q_INVOKABLE bool joinWithCode(const QString &code, const QString &folder);
    // Where a new clone of url goes by default: ~/PeerType/<name>.
    Q_INVOKABLE QString defaultCloneFolder(const QString &urlOrCode) const;
    // How a peer's base commit relates to ours, for the Share dialog ("" when the same).
    Q_INVOKABLE QString describeBase(const QString &base) const;
    // Shows the document as of a commit in the preview, until exitPreview.
    Q_INVOKABLE void previewCommit(const QString &hash);
    Q_INVOKABLE void exitPreview();
    Q_INVOKABLE void forgetRecent(const QString &path);
    // The preview's cards. The entries of the project's .bib files: [{key, type, title, author,
    // year, path}].
    Q_INVOKABLE QVariantList bibEntries() const;
    // Renames a label and every reference to it in the project's Typst files. The edits for
    // the file the editor shows (editorPath) are returned, [{start, end, text}] from last to
    // first, for the editor to make; the other files are changed here. Empty, with a message,
    // when a name cannot be a label.
    Q_INVOKABLE QVariantList renameLabel(const QString &from, const QString &to,
                                         const QString &editorPath);
    // Which screen to show first, for screenshots (PEERTYPE_SCREEN).
    Q_INVOKABLE QString startupScreen() const;
    // A session code to join at startup, for trying (PEERTYPE_JOIN).
    Q_INVOKABLE QString startupJoinCode() const;

  signals:
    void opened();
    void filesChanged();
    void compiled();
    void unsavedChanged();
    void messageChanged();
    void jumpTo(const QString &path, int position);
    // Where a click on the pages put the cursor (the views keep still, unlike a jump).
    void clickedTo(const QString &path, int position);
    void completionsReady(const QString &path, int position, int from, const QVariantList &items);
    void outlineChanged();
    void recentsChanged();
    void busyChanged();
    void previewingChanged();

  private:
    void showMessage(const QString &text);
    void applySettings();
    void refreshOutline();
    void showOutline(const std::vector<text::OutlineEntry> &entries);
    void setBusy(const QString &message);
    void takeResult(const std::shared_ptr<typst::Result> &result, qint64 milliseconds);
    [[nodiscard]] QVariantMap describe(const typst::Diagnostic &diagnostic) const;

    std::unique_ptr<project::Project> project_;
    std::unique_ptr<session::LiveSession> session_;
    std::unique_ptr<session::Scribe> scribe_;
    std::unique_ptr<AppSettings> settings_;
    std::unique_ptr<HistoryModel> history_;
    std::unique_ptr<PageCarets> carets_;
    std::unique_ptr<update::Updater> updater_;
    std::unique_ptr<typst::Compiler> pastCompiler_; // the preview of a past commit
    QTimer outlineTimer_;
    int outlineRequest_{0};
    QVariantList outline_;
    QString busyMessage_;
    QString previewing_;
    QStringList newFolders_; // folders made here, shown in the tree even while empty
    QString dataFolder_;
    qint64 lastCompileMs_{0};
    std::shared_ptr<PageSource> pageSource_ = std::make_shared<PageSource>();
    std::shared_ptr<typst::Result> latest_;
    PageModel pages_;
    QVariantList diagnostics_;
    QString compileStatus_;
    QString message_;
    doc::ClientInfo localMe_; // from git's configuration
    doc::ClientInfo me_;      // with the settings' name and email
};

} // namespace peertype::ui
