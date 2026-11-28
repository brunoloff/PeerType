#include "update/release.hpp"

#include <gtest/gtest.h>

using namespace peertype::update;

TEST(Release, VersionsCompareAsNumbers) {
    EXPECT_LT(compareVersions(QStringLiteral("0.1.0"), QStringLiteral("0.1.1")), 0);
    EXPECT_GT(compareVersions(QStringLiteral("v0.10.0"), QStringLiteral("0.9.9")), 0);
    EXPECT_EQ(compareVersions(QStringLiteral("v0.1"), QStringLiteral("0.1.0")), 0);
    EXPECT_GT(compareVersions(QStringLiteral("1.0.0"), QStringLiteral("0.99.99")), 0);
}

TEST(Release, ReadsGitHubsLatestRelease) {
    const QByteArray json = R"({"tag_name": "v0.2.0", "draft": false,
        "html_url": "https://github.com/o/r/releases/tag/v0.2.0",
        "assets": [
          {"name": "PeerType-0.2.0-aarch64.AppImage", "browser_download_url": "https://x/a"},
          {"name": "PeerType-0.2.0-x86_64.AppImage", "browser_download_url": "https://x/b"},
          {"name": "SHA256SUMS", "browser_download_url": "https://x/sums"}]})";
    const auto release = parseRelease(json, QStringLiteral("x86_64"));
    ASSERT_TRUE(release);
    EXPECT_EQ(release->version, QStringLiteral("0.2.0"));
    EXPECT_EQ(release->fileName, QStringLiteral("PeerType-0.2.0-x86_64.AppImage"));
    EXPECT_EQ(release->appImage, QUrl(QStringLiteral("https://x/b")));
    EXPECT_EQ(release->sums, QUrl(QStringLiteral("https://x/sums")));
    EXPECT_FALSE(parseRelease(json, QStringLiteral("riscv64")));
    EXPECT_FALSE(parseRelease("not json", QStringLiteral("x86_64")));
    EXPECT_FALSE(parseRelease(R"({"tag_name": "v1", "draft": true, "assets": []})",
                              QStringLiteral("x86_64")));
}

TEST(Release, FindsAFilesChecksum) {
    const QByteArray sums = "ABC123  PeerType-0.2.0-x86_64.AppImage\ndef456 *other.bin\n";
    EXPECT_EQ(checksumFor(sums, QStringLiteral("PeerType-0.2.0-x86_64.AppImage")), "abc123");
    EXPECT_EQ(checksumFor(sums, QStringLiteral("other.bin")), "def456");
    EXPECT_FALSE(checksumFor(sums, QStringLiteral("missing")));
}

TEST(Release, NamesTheNewAppImage) {
    const Release release{
        QStringLiteral("0.2.0"), {}, QStringLiteral("PeerType-0.2.0-x86_64.AppImage"), {}, {}};
    EXPECT_EQ(newFileName(QStringLiteral("PeerType-0.1.0-x86_64.AppImage"), QStringLiteral("0.1.0"),
                          release),
              QStringLiteral("PeerType-0.2.0-x86_64.AppImage"));
    EXPECT_EQ(newFileName(QStringLiteral("peertype.AppImage"), QStringLiteral("0.1.0"), release),
              QStringLiteral("peertype.AppImage"));
}

TEST(Release, LaunchersFollowTheNewAppImage) {
    const QString entry = QStringLiteral(
        "[Desktop Entry]\nName=PeerType\nExec=\"/apps/PeerType-0.1.0.AppImage\" %f\n"
        "TryExec=/apps/PeerType-0.1.0.AppImage\nComment=/apps/PeerType-0.1.0.AppImage\n");
    const QString moved = relaunched(entry, QStringLiteral("/apps/PeerType-0.1.0.AppImage"),
                                     QStringLiteral("/apps/PeerType-0.2.0.AppImage"));
    EXPECT_TRUE(moved.contains(QStringLiteral("Exec=\"/apps/PeerType-0.2.0.AppImage\" %f")));
    EXPECT_TRUE(moved.contains(QStringLiteral("TryExec=/apps/PeerType-0.2.0.AppImage")));
    EXPECT_TRUE(moved.contains(QStringLiteral("Comment=/apps/PeerType-0.1.0.AppImage")))
        << "only Exec lines";
    EXPECT_EQ(relaunched(entry, QStringLiteral("/other"), QStringLiteral("/x")), entry);
    EXPECT_TRUE(desktopEntry(QStringLiteral("/a/P.AppImage"))
                    .contains(QStringLiteral("Exec=\"/a/P.AppImage\" %f")));
}
