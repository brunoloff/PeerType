#include "doc/project_doc.hpp"

#include <gtest/gtest.h>

using namespace peertype::doc;

namespace {

const QByteArray commit = "3f786850e387550fdab836ed7e6dc881de23001b";
const Texts files{{QStringLiteral("main.typ"), QStringLiteral("#include \"a.typ\"\n")},
                  {QStringLiteral("a.typ"), QStringLiteral("= Title\nHello world.\n")}};

void sync(ProjectDoc &from, ProjectDoc &to) {
    ASSERT_TRUE(to.apply(from.update(to.stateVector())));
}

} // namespace

TEST(ProjectDoc, SeedIsTheSameOnEveryDevice) {
    EXPECT_EQ(ProjectDoc::seedUpdate(commit, files), ProjectDoc::seedUpdate(commit, files));
    EXPECT_NE(ProjectDoc::seedUpdate(commit, files), ProjectDoc::seedUpdate("other", files));
    EXPECT_EQ(ProjectDoc::seedClient(commit), ProjectDoc::seedClient(commit));
}

TEST(ProjectDoc, PeersSeededApartAgreeWithoutDuplicatingText) {
    ProjectDoc a, b;
    ASSERT_TRUE(a.apply(ProjectDoc::seedUpdate(commit, files)));
    ASSERT_TRUE(b.apply(ProjectDoc::seedUpdate(commit, files)));
    ASSERT_TRUE(a.edit(QStringLiteral("a.typ"), 8, 0, QStringLiteral("Oh. ")));
    sync(a, b);
    sync(b, a);
    EXPECT_EQ(a.texts(), b.texts());
    EXPECT_EQ(*b.text(QStringLiteral("a.typ")), QStringLiteral("= Title\nOh. Hello world.\n"));
}

TEST(ProjectDoc, ApplyReportsWhatChanged) {
    ProjectDoc a, b;
    ASSERT_TRUE(a.apply(ProjectDoc::seedUpdate(commit, files)));
    const auto seeded = b.apply(a.update());
    ASSERT_TRUE(seeded);
    EXPECT_EQ(seeded->size(), 2U);
    ASSERT_TRUE(a.edit(QStringLiteral("a.typ"), 2, 5, QStringLiteral("Intro")));
    ASSERT_TRUE(a.addFile(QStringLiteral("b.typ"), QStringLiteral("B")));
    ASSERT_TRUE(a.removeFile(QStringLiteral("main.typ")));
    const auto changes = b.apply(a.update(b.stateVector()));
    ASSERT_TRUE(changes);
    const std::vector<FileChange> expected{
        {FileChange::Kind::Edited, QStringLiteral("a.typ"), 2, 5, QStringLiteral("Intro")},
        {FileChange::Kind::Removed, QStringLiteral("main.typ"), 0, 17, {}},
        {FileChange::Kind::Added, QStringLiteral("b.typ"), 0, 0, QStringLiteral("B")}};
    EXPECT_EQ(*changes, expected);
}

TEST(ProjectDoc, RefusesMalformedUpdates) {
    ProjectDoc doc;
    EXPECT_FALSE(doc.apply(QByteArray("\xff\xff\xff\x01", 4)));
}

TEST(ProjectDoc, RefusesEditsOutOfRangeOrInsideSurrogatePairs) {
    ProjectDoc doc;
    ASSERT_TRUE(doc.addFile(QStringLiteral("x.typ"), QStringLiteral("a\U0001F600b")));
    EXPECT_FALSE(doc.edit(QStringLiteral("x.typ"), 2, 0, QStringLiteral("!")));
    EXPECT_FALSE(doc.edit(QStringLiteral("x.typ"), 1, 1, {}));
    EXPECT_FALSE(doc.edit(QStringLiteral("x.typ"), 5, 0, QStringLiteral("!")));
    EXPECT_FALSE(doc.edit(QStringLiteral("missing.typ"), 0, 0, QStringLiteral("!")));
    EXPECT_FALSE(doc.addFile(QStringLiteral("x.typ"), {}));
    EXPECT_TRUE(doc.edit(QStringLiteral("x.typ"), 3, 1, QStringLiteral("c")));
    EXPECT_EQ(*doc.text(QStringLiteral("x.typ")), QStringLiteral("a\U0001F600c"));
}

TEST(ProjectDoc, LogsOnlyLocalDeletions) {
    ProjectDoc a, b;
    ASSERT_TRUE(a.apply(ProjectDoc::seedUpdate(commit, files)));
    sync(a, b);
    ASSERT_TRUE(a.edit(QStringLiteral("a.typ"), 0, 2, {}));
    sync(a, b);
    ASSERT_TRUE(b.edit(QStringLiteral("a.typ"), 0, 1, {}));
    sync(b, a);
    const auto deletions = a.deletions();
    ASSERT_EQ(deletions.size(), 2U);
    // Both deleted the seed's characters: two by a, then the next one by b.
    const std::uint64_t seed = ProjectDoc::seedClient(commit);
    const auto byA = deletions.at(a.client()).ranges();
    const auto byB = deletions.at(b.client()).ranges();
    ASSERT_EQ(byA.size(), 1U);
    ASSERT_EQ(byB.size(), 1U);
    ASSERT_EQ(byA.at(seed).size(), 1U);
    ASSERT_EQ(byB.at(seed).size(), 1U);
    const ClockRange first = byA.at(seed)[0];
    const ClockRange second = byB.at(seed)[0];
    EXPECT_EQ(first.end - first.start, 2U);
    EXPECT_EQ(second.end - second.start, 1U);
    EXPECT_EQ(second.start, first.end);
}

TEST(ProjectDoc, KeepsClientsAndBase) {
    ProjectDoc a, b;
    a.registerClient({QByteArray(32, 'k'), QStringLiteral("Ana"), QStringLiteral("ana@x"), 5});
    a.setBase(commit);
    sync(a, b);
    const auto clients = b.clients();
    ASSERT_EQ(clients.size(), 1U);
    EXPECT_EQ(clients.at(a.client()).name, QStringLiteral("Ana"));
    EXPECT_EQ(clients.at(a.client()).registered, 5);
    EXPECT_EQ(b.base(), commit);
}

TEST(TextDifference, FindsOneReplacement) {
    const FileChange change =
        textDifference(QStringLiteral("f"), QStringLiteral("abcdef"), QStringLiteral("abXYef"));
    EXPECT_EQ(change.position, 2);
    EXPECT_EQ(change.removed, 2);
    EXPECT_EQ(change.inserted, QStringLiteral("XY"));
}

TEST(TextDifference, KeepsSurrogatePairsWhole) {
    // U+1F600 and U+1F601 share their high surrogate.
    const FileChange change = textDifference(QStringLiteral("f"), QStringLiteral("\U0001F600"),
                                             QStringLiteral("\U0001F601"));
    EXPECT_EQ(change.position, 0);
    EXPECT_EQ(change.removed, 2);
    EXPECT_EQ(change.inserted, QStringLiteral("\U0001F601"));
}
