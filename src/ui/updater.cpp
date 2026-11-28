#include "ui/updater.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>

#include <filesystem>

namespace peertype::update {
namespace {

const QString defaultApi =
    QStringLiteral("https://api.github.com/repos/brunoloff/PeerType/releases/latest");
const QString appId = QStringLiteral("io.github.brunoloff.PeerType");

// The architecture as AppImages name it.
QString arch() {
    const QString cpu = QSysInfo::currentCpuArchitecture();
    return cpu == QStringLiteral("arm64") ? QStringLiteral("aarch64") : cpu;
}

} // namespace

Updater::Updater(QString version, QObject *parent)
    : QObject(parent), version_(std::move(version)), appImage_(qEnvironmentVariable("APPIMAGE")),
      api_(qEnvironmentVariableIsSet("PEERTYPE_UPDATE_URL")
               ? QUrl(qEnvironmentVariable("PEERTYPE_UPDATE_URL"))
               : QUrl(defaultApi)) {}

QNetworkRequest Updater::request(const QUrl &url) const {
    QNetworkRequest request(url);
    // GitHub asks every client for a User-Agent.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PeerType/") + version_);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

void Updater::set(const QString &state, const QString &error) {
    state_ = state;
    error_ = error;
    emit changed();
}

void Updater::check() {
    if (state_ == QStringLiteral("checking") || state_ == QStringLiteral("downloading"))
        return;
    set(QStringLiteral("checking"));
    QNetworkReply *reply = network_.get(request(api_));
    connect(reply, &QNetworkReply::finished, this, [this, reply] { checked(reply); });
}

void Updater::checked(QNetworkReply *reply) {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        set(QStringLiteral("failed"),
            QStringLiteral("Could not check for updates: %1").arg(reply->errorString()));
        return;
    }
    release_ = parseRelease(reply->readAll(), arch());
    if (!release_) {
        set(QStringLiteral("failed"), QStringLiteral("The latest release has no AppImage."));
        return;
    }
    set(compareVersions(release_->version, version_) > 0 ? QStringLiteral("available")
                                                         : QStringLiteral("current"));
}

void Updater::install() {
    if (state_ != QStringLiteral("available") || !release_ || appImage_.isEmpty())
        return;
    progress_ = 0;
    set(QStringLiteral("downloading"));
    if (release_->sums.isEmpty()) {
        set(QStringLiteral("failed"), QStringLiteral("The release has no checksums to verify."));
        return;
    }
    QNetworkReply *reply = network_.get(request(release_->sums));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const auto sum = checksumFor(reply->readAll(), release_->fileName);
        if (reply->error() != QNetworkReply::NoError || !sum)
            set(QStringLiteral("failed"),
                QStringLiteral("Could not read the release's checksums."));
        else
            fetchAppImage(*sum);
    });
}

void Updater::fetchAppImage(const QByteArray &sum) {
    const QString dir = QFileInfo(appImage_).absolutePath();
    part_ = std::make_unique<QFile>(dir + QStringLiteral("/.") + release_->fileName +
                                    QStringLiteral(".part"));
    if (!part_->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        set(QStringLiteral("failed"), QStringLiteral("Cannot write in %1.").arg(dir));
        return;
    }
    hash_.reset();
    QNetworkReply *reply = network_.get(request(release_->appImage));
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        const QByteArray data = reply->readAll();
        part_->write(data);
        hash_.addData(data);
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        progress_ = total > 0 ? double(got) / double(total) : 0;
        emit changed();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, sum] { received(reply, sum); });
}

void Updater::received(QNetworkReply *reply, const QByteArray &sum) {
    reply->deleteLater();
    const QByteArray rest = reply->readAll();
    part_->write(rest);
    hash_.addData(rest);
    part_->close();
    const QString part = part_->fileName();
    if (reply->error() != QNetworkReply::NoError || hash_.result().toHex() != sum) {
        QFile::remove(part);
        set(QStringLiteral("failed"),
            reply->error() != QNetworkReply::NoError
                ? QStringLiteral("The download failed: %1").arg(reply->errorString())
                : QStringLiteral("The download was damaged; try again."));
        return;
    }
    put(part);
}

// The verified download takes the new name (or the current one's place), the launchers follow
// it, and the old AppImage goes.
void Updater::put(const QString &part) {
    QFile::setPermissions(part, QFile::permissions(appImage_) | QFile::ExeOwner | QFile::ExeGroup |
                                    QFile::ExeOther | QFile::ReadOwner | QFile::WriteOwner);
    const QFileInfo current(appImage_);
    const QString target = current.absolutePath() + QLatin1Char('/') +
                           newFileName(current.fileName(), version_, *release_);
    std::error_code error;
    std::filesystem::rename(part.toStdString(), target.toStdString(), error);
    if (error) {
        QFile::remove(part);
        set(QStringLiteral("failed"), QStringLiteral("Could not put the new version in place: %1")
                                          .arg(QString::fromStdString(error.message())));
        return;
    }
    relink(current.absoluteFilePath(), target);
    if (target != current.absoluteFilePath())
        QFile::remove(current.absoluteFilePath());
    installed_ = target;
    set(QStringLiteral("installed"));
}

void Updater::relink(const QString &from, const QString &to) {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    const QDir launchers(folder);
    for (const QString &name : launchers.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
        QFile file(launchers.filePath(name));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString entry = QString::fromUtf8(file.readAll());
        file.close();
        const QString changedEntry = relaunched(entry, from, to);
        if (changedEntry != entry && file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            file.write(changedEntry.toUtf8());
    }
    addLauncher(to);
}

// PeerType's own launcher and icon, unless there is one already.
void Updater::addLauncher(const QString &path) {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    QDir().mkpath(folder);
    QFile entry(folder + QLatin1Char('/') + appId + QStringLiteral(".desktop"));
    if (!entry.exists() && entry.open(QIODevice::WriteOnly))
        entry.write(desktopEntry(path).toUtf8());
    const QString icons = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                          QStringLiteral("/icons/hicolor/256x256/apps");
    QDir().mkpath(icons);
    const QString icon = icons + QLatin1Char('/') + appId + QStringLiteral(".png");
    if (!QFile::exists(icon))
        QFile::copy(QStringLiteral(":/icons/peertype-256.png"), icon);
}

void Updater::restart() {
    if (installed_.isEmpty())
        return;
    QProcess::startDetached(installed_, {});
    QCoreApplication::quit();
}

} // namespace peertype::update
