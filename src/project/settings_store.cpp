#include "project/settings_store.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <stdexcept>

namespace peertype::project {
namespace {

constexpr int maxRecents = 10;

QJsonObject readObject(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

void writeJson(const QString &path, const QJsonDocument &document) {
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(document.toJson()) < 0 || !file.commit())
        throw std::runtime_error("Could not write " + path.toStdString());
}

int clampedInt(const QJsonObject &o, const char *key, int fallback, int low, int high) {
    const int value = o.value(QLatin1StringView(key)).toInt(fallback);
    return std::clamp(value, low, high);
}

} // namespace

Settings loadSettings(const QString &folder) {
    const QJsonObject o = readObject(QDir(folder).filePath(QStringLiteral("settings.json")));
    const Settings d;
    const auto text = [&o](const char *key) { return o.value(QLatin1StringView(key)).toString(); };
    const auto flag = [&o](const char *key, bool fallback) {
        return o.value(QLatin1StringView(key)).toBool(fallback);
    };
    return {text("name"),
            text("email"),
            clampedInt(o, "editorFontSize", d.editorFontSize, 9, 32),
            flag("wrapLines", d.wrapLines),
            flag("authorMargin", d.authorMargin),
            flag("cursorNames", d.cursorNames),
            flag("cursorsInPages", d.cursorsInPages),
            flag("oneSide", d.oneSide),
            flag("pagesWindow", d.pagesWindow),
            clampedInt(o, "autosaveSeconds", d.autosaveSeconds, 5, 3600),
            clampedInt(o, "quietSeconds", d.quietSeconds, 10, 3600),
            flag("pushOnQuit", d.pushOnQuit),
            text("bootstrap"),
            text("discovery"),
            text("stun"),
            text("turn"),
            flag("systemFonts", d.systemFonts),
            flag("allowDownloads", d.allowDownloads)};
}

void saveSettings(const QString &folder, const Settings &s) {
    const QJsonObject o{{QStringLiteral("name"), s.name},
                        {QStringLiteral("email"), s.email},
                        {QStringLiteral("editorFontSize"), s.editorFontSize},
                        {QStringLiteral("wrapLines"), s.wrapLines},
                        {QStringLiteral("authorMargin"), s.authorMargin},
                        {QStringLiteral("cursorNames"), s.cursorNames},
                        {QStringLiteral("cursorsInPages"), s.cursorsInPages},
                        {QStringLiteral("oneSide"), s.oneSide},
                        {QStringLiteral("pagesWindow"), s.pagesWindow},
                        {QStringLiteral("autosaveSeconds"), s.autosaveSeconds},
                        {QStringLiteral("quietSeconds"), s.quietSeconds},
                        {QStringLiteral("pushOnQuit"), s.pushOnQuit},
                        {QStringLiteral("bootstrap"), s.bootstrap},
                        {QStringLiteral("discovery"), s.discovery},
                        {QStringLiteral("stun"), s.stun},
                        {QStringLiteral("turn"), s.turn},
                        {QStringLiteral("systemFonts"), s.systemFonts},
                        {QStringLiteral("allowDownloads"), s.allowDownloads}};
    writeJson(QDir(folder).filePath(QStringLiteral("settings.json")), QJsonDocument(o));
}

std::vector<RecentProject> loadRecents(const QString &folder) {
    std::vector<RecentProject> recents;
    const QJsonObject o = readObject(QDir(folder).filePath(QStringLiteral("recent.json")));
    for (const QJsonValue &value : o.value(QStringLiteral("projects")).toArray()) {
        const QJsonObject entry = value.toObject();
        const QString path = entry.value(QStringLiteral("path")).toString();
        if (!path.isEmpty())
            recents.push_back(
                {path, static_cast<qint64>(entry.value(QStringLiteral("opened")).toDouble())});
    }
    return recents;
}

namespace {

void writeRecents(const QString &folder, const std::vector<RecentProject> &recents);

} // namespace

void forgetRecent(const QString &folder, const QString &path) {
    std::vector<RecentProject> recents = loadRecents(folder);
    std::erase_if(recents, [&path](const RecentProject &r) { return r.path == path; });
    writeRecents(folder, recents);
}

void rememberRecent(const QString &folder, const QString &path, qint64 when) {
    std::vector<RecentProject> recents = loadRecents(folder);
    std::erase_if(recents, [&path](const RecentProject &r) { return r.path == path; });
    recents.insert(recents.begin(), {path, when});
    writeRecents(folder, recents);
}

namespace {

void writeRecents(const QString &folder, const std::vector<RecentProject> &given) {
    std::vector<RecentProject> recents = given;
    if (recents.size() > maxRecents)
        recents.resize(maxRecents);
    QJsonArray list;
    for (const RecentProject &r : recents)
        list.append(QJsonObject{{QStringLiteral("path"), r.path},
                                {QStringLiteral("opened"), static_cast<double>(r.opened)}});
    writeJson(QDir(folder).filePath(QStringLiteral("recent.json")),
              QJsonDocument(QJsonObject{{QStringLiteral("projects"), list}}));
}

} // namespace

QString loadMainFile(const QString &folder, const QString &project) {
    const QJsonObject o = readObject(QDir(folder).filePath(QStringLiteral("projects.json")));
    return o.value(project).toObject().value(QStringLiteral("mainFile")).toString();
}

void saveMainFile(const QString &folder, const QString &project, const QString &mainFile) {
    const QString path = QDir(folder).filePath(QStringLiteral("projects.json"));
    QJsonObject o = readObject(path);
    QJsonObject entry = o.value(project).toObject();
    entry.insert(QStringLiteral("mainFile"), mainFile);
    o.insert(project, entry);
    writeJson(path, QJsonDocument(o));
}

} // namespace peertype::project
