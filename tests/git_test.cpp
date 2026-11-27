#include "git_fixture.hpp"

using namespace peertype::git;
using peertype::testing::GitFixture;

TEST_F(GitFixture, ReadsTheFilesOfACommit) {
    const QByteArray head = commitFiles(clone, {{"main.typ", "Hello"}, {"ch/a.typ", "A"}});
    const Repository repository(clone);
    const TreeFiles files = repository.files(head);
    ASSERT_EQ(files.size(), 2U);
    const auto blobs = repository.blobs({files.at(QStringLiteral("ch/a.typ")).blob});
    EXPECT_EQ(blobs.begin()->second, QByteArray("A"));
    const TreeFiles sub = repository.files(head, QStringLiteral("ch"));
    ASSERT_EQ(sub.size(), 1U);
    EXPECT_TRUE(sub.contains(QStringLiteral("a.typ")));
}

TEST_F(GitFixture, WritesNestedTreesAndCommitsWithAuthorAndCommitter) {
    const Repository repository(clone);
    const TreeFiles files{
        {QStringLiteral("a/b/c.typ"), {QStringLiteral("100644"), repository.writeBlob("C")}},
        {QStringLiteral("main.typ"), {QStringLiteral("100644"), repository.writeBlob("M")}}};
    const QByteArray tree = repository.writeTree(files);
    const QByteArray commit =
        repository.commit({tree,
                           {},
                           QStringLiteral("First"),
                           {QStringLiteral("Ana"), QStringLiteral("ana@x")},
                           {QStringLiteral("Scribe"), QStringLiteral("scribe@x")}});
    EXPECT_EQ(repository.files(commit).size(), 2U);
    const QByteArray log =
        repository
            .run({QStringLiteral("log"), QStringLiteral("-1"),
                  QStringLiteral("--format=%an <%ae>|%cn <%ce>|%s"), QString::fromLatin1(commit)})
            .out.trimmed();
    EXPECT_EQ(log, QByteArray("Ana <ana@x>|Scribe <scribe@x>|First"));
}

TEST_F(GitFixture, RecognisesCommitsPushedWithPeerTypeUnderEitherName) {
    const QByteArray head = commitFiles(clone, {{"main.typ", "x"}});
    const Repository repository(clone);
    const auto commitWith = [&](const QByteArray &parent, const QString &message) {
        const QByteArray tree = repository
                                    .run({QStringLiteral("rev-parse"),
                                          QString::fromLatin1(parent) + QStringLiteral("^{tree}")})
                                    .out.trimmed();
        return repository.commit({tree,
                                  {parent},
                                  message,
                                  {QStringLiteral("Ana"), QStringLiteral("ana@x")},
                                  {QStringLiteral("Ana"), QStringLiteral("ana@x")}});
    };
    const QByteArray now = commitWith(head, QStringLiteral("New\n\nPushed-with: PeerType"));
    const QByteArray before = commitWith(now, QStringLiteral("Old\n\nPushed-with: PeerTex"));
    const QByteArray plain = commitWith(before, QStringLiteral("By hand"));
    const std::vector<CommitInfo> log = repository.log(QString::fromLatin1(plain), 3);
    ASSERT_EQ(log.size(), 3U);
    EXPECT_FALSE(log[0].viaPeerType);
    EXPECT_TRUE(log[1].viaPeerType);
    EXPECT_TRUE(log[2].viaPeerType);
}

TEST_F(GitFixture, ReplacesOnlyTheSubtree) {
    const QByteArray head = commitFiles(clone, {{"doc/main.typ", "old"}, {"README", "keep"}});
    const Repository repository(clone);
    const QByteArray tree = repository.replaceSubtree(
        head, QStringLiteral("doc"),
        {{QStringLiteral("new.typ"), {QStringLiteral("100644"), repository.writeBlob("new")}}});
    const QByteArray commit = repository.commit(
        {tree, {head}, QStringLiteral("m"), {QStringLiteral("a"), {}}, {QStringLiteral("a"), {}}});
    const TreeFiles files = repository.files(commit);
    EXPECT_TRUE(files.contains(QStringLiteral("README")));
    EXPECT_TRUE(files.contains(QStringLiteral("doc/new.typ")));
    EXPECT_FALSE(files.contains(QStringLiteral("doc/main.typ")));
}

TEST_F(GitFixture, UpdatesRefsOnlyFromTheExpectedCommit) {
    const QByteArray first = commitFiles(clone, {{"a", "1"}});
    const QByteArray second = commitFiles(clone, {{"a", "2"}});
    const Repository repository(clone);
    EXPECT_TRUE(repository.updateRef(QStringLiteral("refs/heads/x"), first));
    EXPECT_FALSE(repository.updateRef(QStringLiteral("refs/heads/x"), second, second));
    EXPECT_TRUE(repository.updateRef(QStringLiteral("refs/heads/x"), second, first));
    EXPECT_EQ(repository.resolve(QStringLiteral("refs/heads/x")), second);
    EXPECT_FALSE(repository.resolve(QStringLiteral("refs/heads/missing")));
}

TEST_F(GitFixture, PushIsRejectedWhenTheRemoteMovedOn) {
    const QByteArray base = commitFiles(clone, {{"a", "1"}});
    const Repository repository(clone);
    ASSERT_EQ(repository.push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                              QStringLiteral("main")),
              PushResult::Pushed);
    // Someone else pushes on top of base.
    const QString other = cloneRemote(QStringLiteral("other"));
    commitFiles(other, {{"a", "theirs"}});
    Repository(other).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                           QStringLiteral("main"));
    const QByteArray ours = commitFiles(clone, {{"a", "ours"}});
    EXPECT_EQ(repository.push(QStringLiteral("origin"), QString::fromLatin1(ours),
                              QStringLiteral("main")),
              PushResult::Rejected);
    EXPECT_TRUE(repository.fetch(QStringLiteral("origin"), QStringLiteral("main"),
                                 QStringLiteral("refs/peertype/remote")));
    EXPECT_FALSE(
        repository.isAncestor(*repository.resolve(QStringLiteral("refs/peertype/remote")), ours));
    EXPECT_EQ(
        repository.mergeBase(ours, *repository.resolve(QStringLiteral("refs/peertype/remote"))),
        base);
    EXPECT_FALSE(repository.fetch(QStringLiteral("origin"), QStringLiteral("nope"),
                                  QStringLiteral("refs/peertype/n")));
}

TEST(MergeTexts, MergesCleanlyOrMarksConflicts) {
    const MergeOutcome clean = mergeTexts(QStringLiteral("a\nb\nc\n"), QStringLiteral("A\nb\nc\n"),
                                          QStringLiteral("a\nb\nC\n"), QStringLiteral("session"),
                                          QStringLiteral("remote"));
    EXPECT_FALSE(clean.conflicts);
    EXPECT_EQ(clean.text, QStringLiteral("A\nb\nC\n"));
    const MergeOutcome conflict =
        mergeTexts(QStringLiteral("a\n"), QStringLiteral("ours\n"), QStringLiteral("theirs\n"),
                   QStringLiteral("session"), QStringLiteral("remote"));
    EXPECT_TRUE(conflict.conflicts);
    EXPECT_TRUE(conflict.text.contains(QStringLiteral("<<<<<<< session")));
    EXPECT_TRUE(conflict.text.contains(QStringLiteral(">>>>>>> remote")));
}
