#pragma once

#include <QByteArray>

#include <optional>
#include <vector>

namespace peertype::session {

// Large messages travel as parts: one marker byte, the part's index and the count (both
// 32-bit big-endian), then a slice of the message. Small ones travel whole, starting with
// any other byte.
inline constexpr char partMarker = '\xff';
inline constexpr qsizetype partBytes = 1024 * 1024;

[[nodiscard]] std::vector<QByteArray> splitMessage(const QByteArray &message);

// Rebuilds messages from what one peer sends, in order.
class Assembler {
  public:
    enum class Status { Incomplete, Complete, Invalid };
    explicit Assembler(qsizetype limit) : limit_(limit) {}
    // Invalid when the parts break the rules or grow past the limit; the state is then reset.
    Status add(const QByteArray &bytes);
    [[nodiscard]] QByteArray take();

  private:
    qsizetype limit_;
    QByteArray message_;
    quint32 next_{0};
    quint32 count_{0};
    bool complete_{false};
};

} // namespace peertype::session
