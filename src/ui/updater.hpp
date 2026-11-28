#pragma once

#include "update/release.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QtQml/qqmlregistration.h>

#include <memory>

namespace peertype::update {

// Updates the AppImage from the project's GitHub releases: checks for a newer one, downloads
// it beside the running one (checked against the release's SHA256SUMS), makes the launchers
// that ran the old one run it, and restarts into it. Other builds (from source, a package) can
// check, to say a newer version exists, but not install.
//   state: "" (not checked), "checking", "current", "available", "downloading", "installed",
//   "failed" (error says why)
class Updater : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString latest READ latest NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QUrl page READ page NOTIFY changed)
    Q_PROPERTY(bool canInstall READ canInstall CONSTANT)

  public:
    // version: this build's. The release API, the AppImage's path and where launchers live come
    // from PEERTYPE_UPDATE_URL (default: GitHub's latest release), APPIMAGE (set by the
    // AppImage itself) and XDG_DATA_HOME.
    explicit Updater(QString version, QObject *parent = nullptr);

    [[nodiscard]] QString version() const { return version_; }
    [[nodiscard]] QString latest() const { return release_ ? release_->version : QString(); }
    [[nodiscard]] QString state() const { return state_; }
    [[nodiscard]] double progress() const { return progress_; }
    [[nodiscard]] QString error() const { return error_; }
    [[nodiscard]] QUrl page() const { return release_ ? release_->page : QUrl(); }
    [[nodiscard]] bool canInstall() const { return !appImage_.isEmpty(); }

    Q_INVOKABLE void check();
    // Downloads and installs the newer version found by check().
    Q_INVOKABLE void install();
    // Starts the installed version and quits this one.
    Q_INVOKABLE void restart();

  signals:
    void changed();

  private:
    void checked(QNetworkReply *reply);
    void fetchAppImage(const QByteArray &sum);
    void received(QNetworkReply *reply, const QByteArray &sum);
    void put(const QString &part);
    void relink(const QString &from, const QString &to);
    void addLauncher(const QString &path);
    void set(const QString &state, const QString &error = {});
    QNetworkRequest request(const QUrl &url) const;

    QString version_;
    QString appImage_;
    QUrl api_;
    QString state_;
    double progress_{0};
    QString error_;
    std::optional<Release> release_;
    QString installed_;
    QNetworkAccessManager network_;
    std::unique_ptr<QFile> part_;
    QCryptographicHash hash_{QCryptographicHash::Sha256};
};

} // namespace peertype::update
