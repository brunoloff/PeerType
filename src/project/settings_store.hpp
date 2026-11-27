#pragma once

#include <QString>

#include <vector>

namespace peertype::project {

// What the user chose in Settings, kept as settings.json in the data folder. Empty network
// fields mean PeerType's defaults; environment variables still take precedence over them.
struct Settings {
    QString name;  // empty: git's user.name
    QString email; // empty: git's user.email
    int editorFontSize{14};
    bool wrapLines{true};
    bool authorMargin{true};
    bool cursorNames{true};
    bool cursorsInPages{true}; // editor cursors drawn on the preview's pages
    bool oneSide{false};       // show only the side where the cursor is active
    bool pagesWindow{false};   // the pages in a window of their own
    int autosaveSeconds{30};
    int quietSeconds{60};
    bool pushOnQuit{true};
    QString bootstrap;
    QString discovery;
    QString stun;
    QString turn;
    bool systemFonts{true};
    bool allowDownloads{true};
    bool operator==(const Settings &) const = default;
};

[[nodiscard]] Settings loadSettings(const QString &folder);
// Throws std::runtime_error if the file cannot be written.
void saveSettings(const QString &folder, const Settings &settings);

struct RecentProject {
    QString path;
    qint64 opened{0}; // seconds since the epoch
    bool operator==(const RecentProject &) const = default;
};

// The projects opened lately, newest first (at most ten).
[[nodiscard]] std::vector<RecentProject> loadRecents(const QString &folder);
void rememberRecent(const QString &folder, const QString &path, qint64 when);
void forgetRecent(const QString &folder, const QString &path);

// The main file chosen for a project folder (kept in the data folder's projects.json), or ""
// when none was chosen.
[[nodiscard]] QString loadMainFile(const QString &folder, const QString &project);
// Throws std::runtime_error if the file cannot be written.
void saveMainFile(const QString &folder, const QString &project, const QString &mainFile);

} // namespace peertype::project
