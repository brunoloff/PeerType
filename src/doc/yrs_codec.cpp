#include "doc/yrs_codec.hpp"

#include <algorithm>
#include <limits>

namespace peertype::doc {
namespace {

void writeVarUint(QByteArray &out, std::uint64_t value) {
    while (value >= 0x80) {
        out.append(static_cast<char>((value & 0x7f) | 0x80));
        value >>= 7;
    }
    out.append(static_cast<char>(value));
}

class Reader {
  public:
    explicit Reader(QByteArrayView bytes) : bytes_(bytes) {}

    std::optional<std::uint64_t> varUint() {
        std::uint64_t value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (position_ >= bytes_.size())
                return std::nullopt;
            const auto byte = static_cast<std::uint8_t>(bytes_[position_++]);
            value |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
            if ((byte & 0x80) == 0)
                return value;
        }
        return std::nullopt;
    }

    std::optional<std::uint32_t> clock() {
        const auto value = varUint();
        if (!value || *value > std::numeric_limits<std::uint32_t>::max())
            return std::nullopt;
        return static_cast<std::uint32_t>(*value);
    }

    [[nodiscard]] bool done() const { return position_ == bytes_.size(); }

  private:
    QByteArrayView bytes_;
    qsizetype position_{0};
};

std::optional<StateVector> readStateVector(Reader &reader) {
    const auto count = reader.varUint();
    if (!count)
        return std::nullopt;
    StateVector vector;
    for (std::uint64_t i = 0; i < *count; ++i) {
        const auto client = reader.varUint();
        const auto clock = client ? reader.clock() : std::nullopt;
        if (!clock)
            return std::nullopt;
        vector[*client] = *clock;
    }
    return vector;
}

std::optional<IdSet> readIdSet(Reader &reader) {
    const auto clients = reader.varUint();
    if (!clients)
        return std::nullopt;
    IdSet set;
    for (std::uint64_t i = 0; i < *clients; ++i) {
        const auto client = reader.varUint();
        const auto count = client ? reader.varUint() : std::nullopt;
        if (!count)
            return std::nullopt;
        for (std::uint64_t r = 0; r < *count; ++r) {
            const auto start = reader.clock();
            const auto length = start ? reader.clock() : std::nullopt;
            if (!length || *length > std::numeric_limits<std::uint32_t>::max() - *start)
                return std::nullopt;
            set.add(*client, {*start, *start + *length});
        }
    }
    return set;
}

void writeIdSet(QByteArray &out, const IdSet &set) {
    writeVarUint(out, set.ranges().size());
    for (const auto &[client, ranges] : set.ranges()) {
        writeVarUint(out, client);
        writeVarUint(out, ranges.size());
        for (const ClockRange &range : ranges) {
            writeVarUint(out, range.start);
            writeVarUint(out, range.end - range.start);
        }
    }
}

void writeStateVector(QByteArray &out, const StateVector &vector) {
    writeVarUint(out, vector.size());
    for (const auto &[client, clock] : vector) {
        writeVarUint(out, client);
        writeVarUint(out, clock);
    }
}

} // namespace

void IdSet::add(std::uint64_t client, ClockRange range) {
    if (range.start >= range.end)
        return;
    std::vector<ClockRange> &list = ranges_[client];
    list.push_back(range);
    std::sort(list.begin(), list.end(),
              [](const ClockRange &a, const ClockRange &b) { return a.start < b.start; });
    std::vector<ClockRange> merged;
    for (const ClockRange &next : list) {
        if (!merged.empty() && next.start <= merged.back().end)
            merged.back().end = std::max(merged.back().end, next.end);
        else
            merged.push_back(next);
    }
    list = std::move(merged);
}

void IdSet::add(const IdSet &other) {
    for (const auto &[client, ranges] : other.ranges_)
        for (const ClockRange &range : ranges)
            add(client, range);
}

bool IdSet::contains(std::uint64_t client, std::uint32_t clock) const {
    const auto found = ranges_.find(client);
    if (found == ranges_.end())
        return false;
    return std::any_of(found->second.begin(), found->second.end(),
                       [clock](const ClockRange &r) { return clock >= r.start && clock < r.end; });
}

bool IdSet::containsAll(const IdSet &other) const {
    for (const auto &[client, ranges] : other.ranges_) {
        const auto found = ranges_.find(client);
        for (const ClockRange &range : ranges) {
            // Ranges are merged, so a covered range lies within a single one of ours.
            const bool covered =
                found != ranges_.end() &&
                std::any_of(found->second.begin(), found->second.end(), [&](const ClockRange &r) {
                    return r.start <= range.start && range.end <= r.end;
                });
            if (!covered)
                return false;
        }
    }
    return true;
}

QByteArray encodeStateVector(const StateVector &vector) {
    QByteArray out;
    writeStateVector(out, vector);
    return out;
}

std::optional<StateVector> decodeStateVector(QByteArrayView bytes) {
    Reader reader(bytes);
    auto vector = readStateVector(reader);
    return vector && reader.done() ? vector : std::nullopt;
}

QByteArray encodeIdSet(const IdSet &set) {
    QByteArray out;
    writeIdSet(out, set);
    return out;
}

std::optional<IdSet> decodeIdSet(QByteArrayView bytes) {
    Reader reader(bytes);
    auto set = readIdSet(reader);
    return set && reader.done() ? set : std::nullopt;
}

QByteArray encodeSnapshot(const Snapshot &snapshot) {
    QByteArray out;
    writeIdSet(out, snapshot.deleted);
    writeStateVector(out, snapshot.state);
    return out;
}

std::optional<Snapshot> decodeSnapshot(QByteArrayView bytes) {
    Reader reader(bytes);
    auto deleted = readIdSet(reader);
    auto state = deleted ? readStateVector(reader) : std::nullopt;
    if (!state || !reader.done())
        return std::nullopt;
    return Snapshot{std::move(*state), std::move(*deleted)};
}

bool covers(const StateVector &outer, const StateVector &inner) {
    return std::all_of(inner.begin(), inner.end(), [&outer](const auto &entry) {
        const auto found = outer.find(entry.first);
        return entry.second == 0 || (found != outer.end() && found->second >= entry.second);
    });
}

} // namespace peertype::doc
