#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

namespace peertype::update {

// A release on GitHub, as far as updating the AppImage needs it.
struct Release {
    QString version;  // "0.2.0", without the tag's "v"
    QUrl page;        // the release's page, for people
    QString fileName; // the AppImage's file name
    QUrl appImage;    // where to download it
    QUrl sums;        // the release's SHA256SUMS, if it has one
};

// Compares two versions such as "0.1.0" and "v0.10.2" part by part, as numbers: negative when
// a is older, zero when they are the same, positive when a is newer.
[[nodiscard]] int compareVersions(const QString &a, const QString &b);

// The release GitHub's API describes (its "latest release" answer), with the AppImage for this
// architecture ("x86_64"); nullopt if the answer is not one or has no such AppImage.
[[nodiscard]] std::optional<Release> parseRelease(const QByteArray &json, const QString &arch);

// The SHA-256 (lower-case hex) a SHA256SUMS file gives for a file, as `sha256sum` writes them.
[[nodiscard]] std::optional<QByteArray> checksumFor(const QByteArray &sums,
                                                    const QString &fileName);

// The name the new AppImage gets beside the current one: the release's own name when the
// current one names its version (PeerType-0.1.0-x86_64.AppImage), else the current name, which
// people may have chosen.
[[nodiscard]] QString newFileName(const QString &currentName, const QString &currentVersion,
                                  const Release &release);

// A desktop entry with every Exec and TryExec that runs `from` running `to` instead; the text
// unchanged if none does.
[[nodiscard]] QString relaunched(const QString &entry, const QString &from, const QString &to);

// PeerType's own desktop entry, running the AppImage at `path`.
[[nodiscard]] QString desktopEntry(const QString &path);

} // namespace peertype::update
