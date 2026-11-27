#include "session/mesh_parts.hpp"

#include <QtEndian>

namespace peertype::session {
namespace {

constexpr qsizetype headerBytes = 9;

quint32 readU32(const QByteArray &bytes, qsizetype at) {
    return qFromBigEndian<quint32>(bytes.constData() + at);
}

void appendU32(QByteArray &bytes, quint32 value) {
    char buffer[4];
    qToBigEndian(value, buffer);
    bytes.append(buffer, 4);
}

} // namespace

std::vector<QByteArray> splitMessage(const QByteArray &message) {
    if (message.size() <= partBytes && !message.startsWith(partMarker))
        return {message};
    const auto count = static_cast<quint32>((message.size() + partBytes - 1) / partBytes);
    std::vector<QByteArray> parts;
    for (quint32 i = 0; i < count; ++i) {
        QByteArray part(1, partMarker);
        appendU32(part, i);
        appendU32(part, count);
        part += message.mid(static_cast<qsizetype>(i) * partBytes, partBytes);
        parts.push_back(std::move(part));
    }
    return parts;
}

Assembler::Status Assembler::add(const QByteArray &bytes) {
    complete_ = false;
    if (!bytes.startsWith(partMarker)) {
        if (count_ != 0) { // a whole message in the middle of parts
            *this = Assembler(limit_);
            return Status::Invalid;
        }
        message_ = bytes;
        complete_ = true;
        return Status::Complete;
    }
    if (bytes.size() <= headerBytes) {
        *this = Assembler(limit_);
        return Status::Invalid;
    }
    const quint32 index = readU32(bytes, 1);
    const quint32 count = readU32(bytes, 5);
    const bool first = index == 0 && count_ == 0;
    if ((first && count < 1) || (!first && (index != next_ || count != count_)) ||
        message_.size() + bytes.size() - headerBytes > limit_) {
        *this = Assembler(limit_);
        return Status::Invalid;
    }
    if (first) {
        message_.clear();
        count_ = count;
    }
    message_ += bytes.mid(headerBytes);
    next_ = index + 1;
    if (next_ < count_)
        return Status::Incomplete;
    next_ = count_ = 0;
    complete_ = true;
    return Status::Complete;
}

QByteArray Assembler::take() {
    QByteArray message;
    if (complete_)
        message.swap(message_);
    complete_ = false;
    return message;
}

} // namespace peertype::session
