#include "git_fixture.hpp"
#include "project/publish.hpp"

using namespace peertype;
using peertype::testing::GitFixture;

namespace {

doc::Stage stage(const char *name, doc::Texts texts) {
    return {{QString::fromUtf8(name), QString::fromUtf8(name) + QStringLiteral("@x"), {}},
            std::move(texts)};
}

project::Target targetFor(const QString &clone, const QByteArray &base,
                          const QString &prefix = {}) {
    project::Target target{git::Repository(clone),   prefix, QStringLiteral("main"),
                           QStringLiteral("origin"), base,   {}};
    target.baseTexts = project::textsAt(target, base);
    return target;
}

QByteArray logOf(const git::Repository &repository, const QString &revision, const char *format) {
    return repository
        .run({QStringLiteral("log"), QStringLiteral("--format=") + QString::fromUtf8(format),
              revision})
        .out.trimmed();
}

const git::Signature scribe{QStringLiteral("Scribe"), QStringLiteral("scribe@x")};

} // namespace

TEST_F(GitFixture, StagesBecomeOneCommitPerAuthorKeepingBinaries) {
    const QByteArray base =
        commitFiles(clone, {{"doc/main.typ", "a"}, {"doc/logo.png", "PNG"}, {"README", "r"}});
    const project::Target target = targetFor(clone, base, QStringLiteral("doc"));
    const QByteArray tip =
        project::commitStages(target,
                              {stage("Ana", {{QStringLiteral("main.typ"), QStringLiteral("ab")}}),
                               stage("Ben", {{QStringLiteral("main.typ"), QStringLiteral("abc")},
                                             {QStringLiteral("new.typ"), QStringLiteral("n")}})},
                              scribe);
    EXPECT_EQ(
        logOf(target.repository, QString::fromLatin1(tip), "%an|%cn|%s"),
        QByteArray(
            "Ben|Scribe|Edit main.typ and new.typ\nAna|Scribe|Edit main.typ\nclone|clone|files"));
    const git::TreeFiles files = target.repository.files(tip);
    EXPECT_TRUE(files.contains(QStringLiteral("doc/logo.png")));
    EXPECT_TRUE(files.contains(QStringLiteral("README")));
    EXPECT_EQ(project::textsAt(target, tip).at(QStringLiteral("main.typ")), QStringLiteral("abc"));
}

TEST_F(GitFixture, PublishPushesAndMovesTheCheckedOutBranch) {
    const QByteArray base = commitFiles(clone, {{"main.typ", "a"}});
    const project::Target target = targetFor(clone, base);
    const QByteArray tip = project::commitStages(
        target, {stage("Ana", {{QStringLiteral("main.typ"), QStringLiteral("b")}})}, scribe);
    EXPECT_EQ(project::publish(target, tip).status, project::PublishStatus::Pushed);
    EXPECT_EQ(git::Repository(remote).resolve(QStringLiteral("refs/heads/main")), tip);
    EXPECT_EQ(target.repository.resolve(QStringLiteral("HEAD")), tip);
    // The index followed, so only the working tree (not yet saved) differs.
    EXPECT_EQ(target.repository
                  .run({QStringLiteral("diff"), QStringLiteral("--cached"),
                        QStringLiteral("--name-only")})
                  .out,
              QByteArray());
    project::publishLive(target, tip);
    EXPECT_EQ(git::Repository(remote).resolve(QStringLiteral("refs/heads/peertype/live/main")),
              tip);
}

TEST_F(GitFixture, PublishReportsDivergenceAndMergesTexts) {
    const QByteArray base = commitFiles(clone, {{"main.typ", "one\ntwo\nthree\n"}});
    git::Repository(clone).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                                QStringLiteral("main"));
    const QString other = cloneRemote(QStringLiteral("other"));
    commitFiles(other, {{"main.typ", "one\ntwo\nTHREE\n"}});
    git::Repository(other).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                                QStringLiteral("main"));

    const project::Target target = targetFor(clone, base);
    const QByteArray tip = project::commitStages(
        target, {stage("Ana", {{QStringLiteral("main.typ"), QStringLiteral("ONE\ntwo\nthree\n")}})},
        scribe);
    const project::PublishOutcome outcome = project::publish(target, tip);
    ASSERT_EQ(outcome.status, project::PublishStatus::Diverged);
    const project::MergeResult merge =
        project::mergeWithRemote(target, tip, outcome.remoteTip, scribe);
    EXPECT_FALSE(merge.conflicts);
    EXPECT_EQ(merge.texts.at(QStringLiteral("main.typ")), QStringLiteral("ONE\ntwo\nTHREE\n"));
    project::Target onRemote = target;
    onRemote.base = outcome.remoteTip;
    EXPECT_EQ(project::publish(onRemote, merge.commit).status, project::PublishStatus::Pushed);
}

TEST_F(GitFixture, FastForwardFollowsAnotherDevicesPush) {
    const QByteArray base = commitFiles(clone, {{"main.typ", "a"}});
    git::Repository(clone).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                                QStringLiteral("main"));
    const QString other = cloneRemote(QStringLiteral("other"));
    const project::Target target = targetFor(clone, base);
    const QByteArray tip = project::commitStages(
        target, {stage("Ana", {{QStringLiteral("main.typ"), QStringLiteral("b")}})}, scribe);
    ASSERT_EQ(project::publish(target, tip).status, project::PublishStatus::Pushed);
    EXPECT_TRUE(project::fastForward(targetFor(other, base), tip));
    EXPECT_EQ(git::Repository(other).resolve(QStringLiteral("refs/heads/main")), tip);
}
