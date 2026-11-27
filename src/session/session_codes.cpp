// Invite codes, saved session secrets and colours.
#include "session/identity.hpp"
#include "session/live_session.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace peertype::session {
namespace {

constexpr auto codePrefix = QLatin1StringView("peertype:");
// Codes made while the app was called PeerTex.
constexpr auto oldCodePrefix = QLatin1StringView("peertex:");

QString secretPath(const QString &folder) {
    const QByteArray key =
        QCryptographicHash::hash(folder.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(dataFolder())
        .filePath(QStringLiteral("sessions/") + QString::fromLatin1(key.left(32)));
}

} // namespace

QString inviteCodeFor(const QByteArray &secret, const QString &repository) {
    constexpr auto options = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;
    QString code = codePrefix + QString::fromLatin1(secret.toBase64(options));
    if (!repository.isEmpty())
        code += QLatin1Char('.') + QString::fromLatin1(repository.toUtf8().toBase64(options));
    return code;
}

std::optional<Invite> parseInvite(const QString &code) {
    const QString trimmed = code.trimmed();
    const qsizetype prefix = trimmed.startsWith(codePrefix)      ? codePrefix.size()
                             : trimmed.startsWith(oldCodePrefix) ? oldCodePrefix.size()
                                                                 : -1;
    if (prefix < 0)
        return std::nullopt;
    const QStringList parts = trimmed.mid(prefix).split(QLatin1Char('.'));
    constexpr auto options =
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors;
    const auto secret = QByteArray::fromBase64Encoding(parts[0].toLatin1(), options);
    if (!secret || secret.decoded.size() != 32 || parts.size() > 2)
        return std::nullopt;
    Invite invite{secret.decoded, {}};
    if (parts.size() == 2) {
        const auto url = QByteArray::fromBase64Encoding(parts[1].toLatin1(), options);
        if (!url)
            return std::nullopt;
        invite.repository = QString::fromUtf8(url.decoded);
    }
    return invite;
}

std::optional<QByteArray> savedSecret(const QString &folder) {
    QFile file(secretPath(folder));
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QByteArray secret = QByteArray::fromHex(file.readAll().trimmed());
    return secret.size() == 32 ? std::optional(secret) : std::nullopt;
}

void saveSecret(const QString &folder, const QByteArray &secret) {
    const QString path = secretPath(folder);
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(secret.toHex()) < 0 ||
        !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) || !file.commit())
        qWarning("PeerType could not save the session secret in %s", qPrintable(path));
}

} // namespace peertype::session
