#pragma once

#include <QByteArray>
#include <QByteArrayView>

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace peertype::doc {

// A Yrs state vector: for each client id, how many of its changes are known (its next clock).
using StateVector = std::map<std::uint64_t, std::uint32_t>;

// A clock range [start, end) of one client's items.
struct ClockRange {
    std::uint32_t start{0};
    std::uint32_t end{0};
    bool operator==(const ClockRange &) const = default;
};

// A set of items, by client: Yrs's delete sets. Ranges are kept sorted and merged.
class IdSet {
  public:
    void add(std::uint64_t client, ClockRange range);
    void add(const IdSet &other);
    [[nodiscard]] bool contains(std::uint64_t client, std::uint32_t clock) const;
    // Whether every item of other is in this set.
    [[nodiscard]] bool containsAll(const IdSet &other) const;
    [[nodiscard]] bool empty() const { return ranges_.empty(); }
    [[nodiscard]] const std::map<std::uint64_t, std::vector<ClockRange>> &ranges() const {
        return ranges_;
    }
    bool operator==(const IdSet &) const = default;

  private:
    std::map<std::uint64_t, std::vector<ClockRange>> ranges_;
};

// A Yrs snapshot: what was known and what of it was deleted.
struct Snapshot {
    StateVector state;
    IdSet deleted;
};

// Yrs's v1 encodings (variable-length unsigned integers throughout). Decoding returns nullopt
// for anything malformed or with bytes left over.
[[nodiscard]] QByteArray encodeStateVector(const StateVector &vector);
[[nodiscard]] std::optional<StateVector> decodeStateVector(QByteArrayView bytes);
[[nodiscard]] QByteArray encodeIdSet(const IdSet &set);
[[nodiscard]] std::optional<IdSet> decodeIdSet(QByteArrayView bytes);
// A snapshot is a delete set followed by a state vector.
[[nodiscard]] QByteArray encodeSnapshot(const Snapshot &snapshot);
[[nodiscard]] std::optional<Snapshot> decodeSnapshot(QByteArrayView bytes);

// True when outer knows at least every change inner knows.
[[nodiscard]] bool covers(const StateVector &outer, const StateVector &inner);

} // namespace peertype::doc
