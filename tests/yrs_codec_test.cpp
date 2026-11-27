#include "doc/yrs_codec.hpp"

#include <gtest/gtest.h>

using namespace peertype::doc;

TEST(IdSet, MergesOverlappingAndAdjacentRanges) {
    IdSet set;
    set.add(7, {5, 8});
    set.add(7, {0, 2});
    set.add(7, {2, 5});
    set.add(7, {10, 12});
    ASSERT_EQ(set.ranges().at(7), (std::vector<ClockRange>{{0, 8}, {10, 12}}));
    EXPECT_TRUE(set.contains(7, 7));
    EXPECT_FALSE(set.contains(7, 9));
    EXPECT_FALSE(set.contains(8, 0));
}

TEST(IdSet, IgnoresEmptyRanges) {
    IdSet set;
    set.add(1, {4, 4});
    EXPECT_TRUE(set.empty());
}

TEST(IdSet, ContainsAllNeedsEveryRangeCovered) {
    IdSet outer;
    outer.add(1, {0, 10});
    IdSet inner;
    inner.add(1, {2, 5});
    EXPECT_TRUE(outer.containsAll(inner));
    inner.add(1, {9, 11});
    EXPECT_FALSE(outer.containsAll(inner));
    IdSet other;
    other.add(2, {0, 1});
    EXPECT_FALSE(outer.containsAll(other));
}

TEST(Codec, RoundTripsSnapshots) {
    Snapshot snapshot;
    snapshot.state = {{1, 3}, {300000, 70000}};
    snapshot.deleted.add(300000, {100, 250});
    snapshot.deleted.add(1, {0, 1});
    const auto decoded = decodeSnapshot(encodeSnapshot(snapshot));
    ASSERT_TRUE(decoded);
    EXPECT_EQ(decoded->state, snapshot.state);
    EXPECT_EQ(decoded->deleted, snapshot.deleted);
}

TEST(Codec, RefusesTruncatedOrTrailingBytes) {
    const QByteArray encoded = encodeStateVector({{1, 2}, {3, 4}});
    EXPECT_TRUE(decodeStateVector(encoded));
    EXPECT_FALSE(decodeStateVector(encoded.left(encoded.size() - 1)));
    EXPECT_FALSE(decodeStateVector(encoded + '\0'));
    EXPECT_FALSE(decodeIdSet(QByteArray("\x01\x05\x01\xff", 4)));
}

TEST(Codec, CoversComparesClocks) {
    EXPECT_TRUE(covers({{1, 5}, {2, 1}}, {{1, 5}}));
    EXPECT_FALSE(covers({{1, 4}}, {{1, 5}}));
    EXPECT_TRUE(covers({}, {{9, 0}}));
}
