#include "ui/updater.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QUrl>

#include <gtest/gtest.h>

using peertype::update::Updater;

namespace {

void write(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

QByteArray read(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool settles(const Updater &updater, const QStringList &states) {
    const QDeadlineTimer deadline(10000);
    while (!states.contains(updater.state()) && !deadline.hasExpired())
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    return states.contains(updater.state());
}

// A release 0.2.0 served from files, an AppImage 0.1.0 "running", and a launcher for it.
class UpdaterTest : public ::testing::Test {
  protected:
    QTemporaryDir root;
    QString arch = QSysInfo::currentCpuArchitecture() == QStringLiteral("arm64")
                       ? QStringLiteral("aarch64")
                       : QSysInfo::currentCpuArchitecture();
    QString oldPath = root.filePath(QStringLiteral("apps/PeerType-0.1.0-") + arch + ".AppImage");
    QString newName = QStringLiteral("PeerType-0.2.0-") + arch + ".AppImage";
    QString newPath = root.filePath(QStringLiteral("apps/") + newName);
    QString launcher = root.filePath(QStringLiteral("data/applications/mine.desktop"));
    QByteArray newBytes = "the new AppImage";

    void serve(const QByteArray &sum) {
        const QString release = root.filePath(QStringLiteral("release"));
        write(release + "/" + newName, newBytes);
        write(release + "/SHA256SUMS", sum + "  " + newName.toUtf8() + "\n");
        const auto url = [&](const QString &name) {
            return QUrl::fromLocalFile(release + "/" + name).toString().toUtf8();
        };
        write(release + "/latest.json",
              R"({"tag_name": "v0.2.0", "html_url": "https://example.org/r", "assets": [)"
              R"({"name": ")" +
                  newName.toUtf8() + R"(", "browser_download_url": ")" + url(newName) +
                  R"("}, {"name": "SHA256SUMS", "browser_download_url": ")" +
                  url(QStringLiteral("SHA256SUMS")) + "\"}]}");
        write(oldPath, "the old AppImage");
        write(launcher, ("[Desktop Entry]\nExec=\"" + oldPath + "\" %f\n").toUtf8());
        qputenv("APPIMAGE", oldPath.toUtf8());
        qputenv("PEERTYPE_UPDATE_URL", url(QStringLiteral("latest.json")));
        qputenv("XDG_DATA_HOME", root.filePath(QStringLiteral("data")).toUtf8());
    }
    void TearDown() override {
        qunsetenv("APPIMAGE");
        qunsetenv("PEERTYPE_UPDATE_URL");
        qunsetenv("XDG_DATA_HOME");
    }
};

} // namespace

TEST_F(UpdaterTest, InstallsTheNewAppImageAndMovesItsLaunchers) {
    serve(QCryptographicHash::hash(newBytes, QCryptographicHash::Sha256).toHex());
    Updater updater(QStringLiteral("0.1.0"));
    EXPECT_TRUE(updater.canInstall());
    updater.check();
    ASSERT_TRUE(settles(updater, {"available", "current", "failed"}))
        << updater.state().toStdString();
    ASSERT_EQ(updater.state(), QStringLiteral("available")) << updater.error().toStdString();
    EXPECT_EQ(updater.latest(), QStringLiteral("0.2.0"));
    updater.install();
    ASSERT_TRUE(settles(updater, {"installed", "failed"}));
    ASSERT_EQ(updater.state(), QStringLiteral("installed")) << updater.error().toStdString();
    EXPECT_EQ(read(newPath), newBytes);
    EXPECT_TRUE(QFileInfo(newPath).isExecutable());
    EXPECT_FALSE(QFile::exists(oldPath)) << "the old version goes";
    EXPECT_TRUE(read(launcher).contains(newPath.toUtf8())) << "the launcher runs the new one";
    const QString own =
        root.filePath(QStringLiteral("data/applications/io.github.brunoloff.PeerType.desktop"));
    EXPECT_TRUE(read(own).contains(newPath.toUtf8()));
}

TEST_F(UpdaterTest, ADamagedDownloadLeavesTheOldVersion) {
    serve(QByteArray(64, '0'));
    Updater updater(QStringLiteral("0.1.0"));
    updater.check();
    ASSERT_TRUE(settles(updater, {"available", "failed"}));
    updater.install();
    ASSERT_TRUE(settles(updater, {"installed", "failed"}));
    EXPECT_EQ(updater.state(), QStringLiteral("failed"));
    EXPECT_FALSE(updater.error().isEmpty());
    EXPECT_TRUE(QFile::exists(oldPath));
    EXPECT_FALSE(QFile::exists(newPath));
    EXPECT_TRUE(QDir(root.filePath(QStringLiteral("apps")))
                    .entryList(QDir::Hidden | QDir::Files)
                    .filter(QStringLiteral(".part"))
                    .isEmpty());
}

TEST_F(UpdaterTest, TheSameVersionIsCurrentAndANonAppImageCannotInstall) {
    serve(QByteArray(64, '0'));
    Updater same(QStringLiteral("0.2.0"));
    same.check();
    ASSERT_TRUE(settles(same, {"available", "current", "failed"}));
    EXPECT_EQ(same.state(), QStringLiteral("current"));
    qunsetenv("APPIMAGE");
    Updater built(QStringLiteral("0.1.0"));
    EXPECT_FALSE(built.canInstall());
    built.check();
    ASSERT_TRUE(settles(built, {"available", "failed"}));
    built.install(); // nothing to install into
    EXPECT_EQ(built.state(), QStringLiteral("available"));
}
