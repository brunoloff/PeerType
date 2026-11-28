#include "update/release.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace peertype::update {
namespace {

QString bare(const QString &version) {
    return version.startsWith(QLatin1Char('v')) ? version.mid(1) : version;
}

} // namespace

int compareVersions(const QString &a, const QString &b) {
    const QStringList x = bare(a).split(QLatin1Char('.'));
    const QStringList y = bare(b).split(QLatin1Char('.'));
    for (qsizetype i = 0; i < std::max(x.size(), y.size()); ++i) {
        const int p = i < x.size() ? x[i].toInt() : 0;
        const int q = i < y.size() ? y[i].toInt() : 0;
        if (p != q)
            return p < q ? -1 : 1;
    }
    return 0;
}

std::optional<Release> parseRelease(const QByteArray &json, const QString &arch) {
    const QJsonObject release = QJsonDocument::fromJson(json).object();
    const QString tag = release.value(QStringLiteral("tag_name")).toString();
    if (tag.isEmpty() || release.value(QStringLiteral("draft")).toBool())
        return std::nullopt;
    Release found{
        bare(tag), QUrl(release.value(QStringLiteral("html_url")).toString()), {}, {}, {}};
    const QString suffix = QLatin1Char('-') + arch + QStringLiteral(".AppImage");
    for (const QJsonValue &value : release.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        const QUrl url(asset.value(QStringLiteral("browser_download_url")).toString());
        if (name.endsWith(suffix)) {
            found.fileName = name;
            found.appImage = url;
        } else if (name == QStringLiteral("SHA256SUMS")) {
            found.sums = url;
        }
    }
    if (found.fileName.isEmpty())
        return std::nullopt;
    return found;
}

std::optional<QByteArray> checksumFor(const QByteArray &sums, const QString &fileName) {
    for (const QByteArray &line : sums.split('\n')) {
        // "<hex>  <name>", or "<hex> *<name>" for binary mode.
        const qsizetype space = line.indexOf(' ');
        if (space < 0)
            continue;
        QByteArray name = line.mid(space).trimmed();
        if (name.startsWith('*'))
            name.remove(0, 1);
        if (QString::fromUtf8(name) == fileName)
            return line.left(space).toLower();
    }
    return std::nullopt;
}

QString newFileName(const QString &currentName, const QString &currentVersion,
                    const Release &release) {
    return currentName.contains(currentVersion) ? release.fileName : currentName;
}

QString relaunched(const QString &entry, const QString &from, const QString &to) {
    QStringList lines = entry.split(QLatin1Char('\n'));
    for (QString &line : lines)
        if ((line.startsWith(QStringLiteral("Exec=")) ||
             line.startsWith(QStringLiteral("TryExec="))) &&
            line.contains(from))
            line.replace(from, to);
    return lines.join(QLatin1Char('\n'));
}

QString desktopEntry(const QString &path) {
    return QStringLiteral("[Desktop Entry]\n"
                          "Type=Application\n"
                          "Name=PeerType\n"
                          "GenericName=Collaborative Typst editor\n"
                          "Comment=Write Typst documents together, peer to peer\n"
                          "Exec=\"%1\" %f\n"
                          "TryExec=%1\n"
                          "Icon=io.github.brunoloff.PeerType\n"
                          "Terminal=false\n"
                          "Categories=Office;WordProcessor;TextEditor;\n"
                          "StartupWMClass=PeerType\n")
        .arg(path);
}

} // namespace peertype::update
