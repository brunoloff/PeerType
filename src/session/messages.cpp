#include "session/messages.hpp"

#include <QCborMap>
#include <QCborValue>

#include <algorithm>
#include <climits>

namespace peertype::session {
namespace {

enum Type : int {
    HelloType = 1,
    SyncType,
    UpdateType,
    StatusType,
    PushedType,
    PushType,
    CursorType
};

QCborMap encodeFields(const Hello &m) {
    return {
        {QStringLiteral("t"), HelloType},     {QStringLiteral("p"), m.protocol},
        {QStringLiteral("m"), m.minProtocol}, {QStringLiteral("b"), QString::fromLatin1(m.base)},
        {QStringLiteral("n"), m.name},        {QStringLiteral("e"), m.email},
        {QStringLiteral("c"), m.color},       {QStringLiteral("s"), m.canPush}};
}
QCborMap encodeFields(const SyncRequest &m) {
    return {{QStringLiteral("t"), SyncType}, {QStringLiteral("v"), m.stateVector}};
}
QCborMap encodeFields(const Update &m) {
    return {{QStringLiteral("t"), UpdateType}, {QStringLiteral("u"), m.update}};
}
QCborMap encodeFields(const RepoStatus &m) {
    return {{QStringLiteral("t"), StatusType}, {QStringLiteral("s"), m.canPush}};
}
QCborMap encodeFields(const RepoPushed &m) {
    return {{QStringLiteral("t"), PushedType},
            {QStringLiteral("c"), QString::fromLatin1(m.commit)},
            {QStringLiteral("r"), m.ref},
            {QStringLiteral("v"), m.snapshot},
            {QStringLiteral("q"), m.squashed}};
}
QCborMap encodeFields(const PushRequest &m) {
    QCborMap messages;
    for (const auto &[author, message] : m.messages)
        messages.insert(author, message);
    return {{QStringLiteral("t"), PushType}, {QStringLiteral("m"), messages}};
}
QCborMap encodeFields(const Cursor &m) {
    return {{QStringLiteral("t"), CursorType},
            {QStringLiteral("f"), m.path},
            {QStringLiteral("p"), m.position},
            {QStringLiteral("a"), m.anchor}};
}

// Field readers that fail on the wrong type.
struct Fields {
    const QCborMap &map;
    bool ok{true};

    QString text(const char *key) {
        const QCborValue value = map.value(QLatin1StringView(key));
        ok = ok && value.isString();
        return value.toString();
    }
    QByteArray bytes(const char *key) {
        const QCborValue value = map.value(QLatin1StringView(key));
        ok = ok && value.isByteArray();
        return value.toByteArray();
    }
    int integer(const char *key) {
        const QCborValue value = map.value(QLatin1StringView(key));
        ok =
            ok && value.isInteger() && value.toInteger() >= INT_MIN && value.toInteger() <= INT_MAX;
        return static_cast<int>(value.toInteger());
    }
    bool flag(const char *key) {
        const QCborValue value = map.value(QLatin1StringView(key));
        ok = ok && value.isBool();
        return value.toBool();
    }
    std::map<QString, QString> textMap(const char *key) {
        std::map<QString, QString> result;
        const QCborValue value = map.value(QLatin1StringView(key));
        ok = ok && value.isMap();
        for (const auto &[k, v] : value.toMap()) {
            ok = ok && k.isString() && v.isString();
            result[k.toString()] = v.toString();
        }
        return result;
    }
    QByteArray hex(const char *key) {
        const QString value = text(key);
        ok = ok && value.size() <= 64 && std::all_of(value.begin(), value.end(), [](QChar c) {
                 return QStringLiteral("0123456789abcdef").contains(c);
             });
        return value.toLatin1();
    }
};

std::optional<Message> decodeMap(const QCborMap &map) {
    Fields f{map};
    std::optional<Message> message;
    switch (f.integer("t")) {
    case HelloType:
        message = Hello{f.integer("p"), f.integer("m"), f.hex("b"), f.text("n"),
                        f.text("e"),    f.integer("c"), f.flag("s")};
        break;
    case SyncType:
        message = SyncRequest{f.bytes("v")};
        break;
    case UpdateType:
        message = Update{f.bytes("u")};
        break;
    case StatusType:
        message = RepoStatus{f.flag("s")};
        break;
    case PushedType:
        message = RepoPushed{f.hex("c"), f.text("r"), f.bytes("v"), f.flag("q")};
        break;
    case PushType:
        message = PushRequest{f.textMap("m")};
        break;
    case CursorType:
        message = Cursor{f.text("f"), f.integer("p"), f.integer("a")};
        break;
    default:
        return std::nullopt;
    }
    return f.ok ? message : std::nullopt;
}

} // namespace

QByteArray encode(const Message &message) {
    return std::visit([](const auto &m) { return QCborValue(encodeFields(m)).toCbor(); }, message);
}

std::optional<Message> decode(QByteArrayView bytes) {
    QCborParserError error;
    const QCborValue value = QCborValue::fromCbor(bytes.toByteArray(), &error);
    if (error.error != QCborError::NoError || !value.isMap())
        return std::nullopt;
    return decodeMap(value.toMap());
}

bool protocolsOverlap(const Hello &hello) {
    return hello.minProtocol <= protocolVersion && minSupportedProtocol <= hello.protocol;
}

} // namespace peertype::session
