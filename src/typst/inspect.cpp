#include "typst/inspect.hpp"

#include <QJsonDocument>

#include <peertype_typst.h>

namespace peertype::typst {
namespace {

// The JSON an engine function gave, freed.
QVariant takeJson(char *json) {
    if (json == nullptr)
        return {};
    const QVariant value = QJsonDocument::fromJson(QByteArray(json)).toVariant();
    pt_string_free(json);
    return value;
}

} // namespace

QVariantMap inspectAt(const QString &text, qsizetype position) {
    if (position < 0)
        return {};
    const QByteArray bytes = text.toUtf8();
    return takeJson(pt_inspect(bytes.constData(), static_cast<std::size_t>(bytes.size()),
                               static_cast<std::size_t>(position)))
        .toMap();
}

QVariantList spacersOf(const QString &text) {
    const QByteArray bytes = text.toUtf8();
    return takeJson(pt_inspect_spacers(bytes.constData(), static_cast<std::size_t>(bytes.size())))
        .toList();
}

QVariantList setRulesOf(const QString &text) {
    const QByteArray bytes = text.toUtf8();
    return takeJson(pt_inspect_set_rules(bytes.constData(), static_cast<std::size_t>(bytes.size())))
        .toList();
}

QVariantMap linkIn(const QString &text, qsizetype position) {
    if (position < 0)
        return {};
    const QByteArray bytes = text.toUtf8();
    return takeJson(pt_inspect_link(bytes.constData(), static_cast<std::size_t>(bytes.size()),
                                    static_cast<std::size_t>(position)))
        .toMap();
}

} // namespace peertype::typst
