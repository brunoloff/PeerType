#include "doc/attribution.hpp"

#include <gtest/gtest.h>

using namespace peertype::doc;

namespace {

const QByteArray commit = "base-commit";
const QString file = QStringLiteral("a.typ");

void sync(ProjectDoc &from, ProjectDoc &to) {
    ASSERT_TRUE(to.apply(from.update(to.stateVector())));
}

// Two devices of two people, both started from the same commit.
struct Session : ::testing::Test {
    ProjectDoc ana, ben;
    Snapshot start;

    void SetUp() override {
        const QByteArray seed =
            ProjectDoc::seedUpdate(commit, {{file, QStringLiteral("Hello world.")}});
        ASSERT_TRUE(ana.apply(seed));
        ASSERT_TRUE(ben.apply(seed));
        start = ana.snapshot();
        ana.registerClient(
            {QByteArray(32, 'a'), QStringLiteral("Ana"), QStringLiteral("ana@x"), 1});
        ben.registerClient(
            {QByteArray(32, 'b'), QStringLiteral("Ben"), QStringLiteral("ben@x"), 2});
        exchange();
    }

    void exchange() {
        sync(ana, ben);
        sync(ben, ana);
    }

    void edit(ProjectDoc &doc, qsizetype at, qsizetype removed, const char *inserted) {
        ASSERT_TRUE(doc.edit(file, at, removed, QString::fromUtf8(inserted)));
        exchange();
    }
};

} // namespace

TEST_F(Session, OneStagePerAuthorInJoinOrder) {
    edit(ben, 5, 0, ",");     // "Hello, world."
    edit(ana, 13, 0, " Hi."); // "Hello, world. Hi."
    const auto stages = attributedStages(ana, start);
    ASSERT_EQ(stages.size(), 2U);
    EXPECT_EQ(stages[0].author.name, QStringLiteral("Ana"));
    EXPECT_EQ(stages[0].texts.at(file), QStringLiteral("Hello world. Hi."));
    EXPECT_EQ(stages[1].author.name, QStringLiteral("Ben"));
    EXPECT_EQ(stages[1].texts.at(file), QStringLiteral("Hello, world. Hi."));
}

TEST_F(Session, InterleavedInsertionsAndDeletionsStayWithTheirAuthors) {
    edit(ana, 5, 0, " big"); // "Hello big world."
    edit(ben, 8, 0, "[B]");  // inside Ana's insertion: "Hello bi[B]g world."
    edit(ana, 9, 1, "<A>");  // inside Ben's insertion: "Hello bi[<A>]g world."
    edit(ben, 0, 6, {});     // Ben deletes base text: "bi[<A>]g world."
    const auto stages = attributedStages(ben, start);
    ASSERT_EQ(stages.size(), 2U);
    // Ana alone: her insertions, but not Ben's text she typed into.
    EXPECT_EQ(stages[0].texts.at(file), QStringLiteral("Hello bi<A>g world."));
    EXPECT_EQ(stages[1].texts.at(file), *ben.text(file));
    EXPECT_EQ(*ben.text(file), QStringLiteral("bi[<A>]g world."));
}

TEST_F(Session, FilesAddedAndRemovedBelongToTheirAuthor) {
    ASSERT_TRUE(ben.addFile(QStringLiteral("b.typ"), QStringLiteral("B")));
    exchange();
    ASSERT_TRUE(ana.removeFile(file));
    exchange();
    const auto stages = attributedStages(ana, start);
    ASSERT_EQ(stages.size(), 2U);
    EXPECT_EQ(stages[0].texts, Texts{});
    EXPECT_EQ(stages[1].texts, (Texts{{QStringLiteral("b.typ"), QStringLiteral("B")}}));
}

TEST_F(Session, OnlyChangesSinceTheSnapshotCount) {
    edit(ana, 0, 0, "A ");
    const Snapshot pushed = ana.snapshot();
    edit(ben, 0, 0, "B ");
    const auto stages = attributedStages(ana, pushed);
    ASSERT_EQ(stages.size(), 1U);
    EXPECT_EQ(stages[0].author.name, QStringLiteral("Ben"));
    EXPECT_EQ(stages[0].texts.at(file), QStringLiteral("B A Hello world."));
}

TEST_F(Session, NoChangesNoStages) { EXPECT_TRUE(attributedStages(ana, start).empty()); }

TEST_F(Session, ChangesUndoneByOthersGiveNoStage) {
    edit(ben, 0, 0, "x");
    edit(ana, 0, 1, {});
    const auto stages = attributedStages(ana, start);
    EXPECT_TRUE(stages.empty());
}

TEST_F(Session, UnregisteredClientsAreUnknown) {
    ProjectDoc stranger;
    sync(ana, stranger);
    ASSERT_TRUE(stranger.edit(file, 0, 0, QStringLiteral("? ")));
    sync(stranger, ana);
    const auto stages = attributedStages(ana, start);
    ASSERT_EQ(stages.size(), 1U);
    EXPECT_EQ(stages[0].author.name, QStringLiteral("Unknown"));
    EXPECT_EQ(stages[0].author.clients, std::vector<std::uint64_t>{stranger.client()});
}

TEST_F(Session, DevicesOfOnePersonShareAStage) {
    ProjectDoc laptop;
    sync(ana, laptop);
    laptop.registerClient({QByteArray(32, 'c'), QStringLiteral("Ana"), QStringLiteral("ana@x"), 3});
    ASSERT_TRUE(laptop.edit(file, 0, 0, QStringLiteral("L ")));
    sync(laptop, ana);
    edit(ana, 0, 0, "D ");
    const auto stages = attributedStages(ana, start);
    ASSERT_EQ(stages.size(), 1U);
    EXPECT_EQ(stages[0].author.clients.size(), 2U);
}
