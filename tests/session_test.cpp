#include "git_fixture.hpp"
#include "session/live_session.hpp"
#include "session/mesh_parts.hpp"
#include "session/scribe.hpp"
#include "wait.hpp"

#include <QCoreApplication>

#include <opendht.h>
#include <sodium.h>

using namespace peertype;
using namespace peertype::session;
using peertype::git::Repository;
using peertype::testing::waitUntil;

TEST(Messages, RoundTripAndRefuseMalformed) {
    const std::vector<Message> messages{
        Hello{1, 1, "abc123", QStringLiteral("Ana"), QStringLiteral("a@x"), 3, true},
        SyncRequest{QByteArray("\x01\x02", 2)},
        Update{QByteArray(5, 'u')},
        RepoStatus{true},
        RepoPushed{"deadbeef", QStringLiteral("refs/heads/main"), "snap", true},
        PushRequest{},
        Cursor{QStringLiteral("main.typ"), 4, 2}};
    for (const Message &message : messages)
        EXPECT_EQ(decode(encode(message)), message);
    EXPECT_FALSE(decode(QByteArray("not cbor")));
    // A hello whose base is not hex.
    QByteArray bad = encode(Hello{1, 1, "abc", {}, {}, 0, false});
    bad.replace("abc", "XYZ");
    EXPECT_FALSE(decode(bad));
}

TEST(Parts, SplitAndReassemble) {
    const QByteArray big(3 * partBytes + 7, 'x');
    const auto parts = splitMessage(big);
    ASSERT_EQ(parts.size(), 4U);
    Assembler assembler(Mesh::maxMessageBytes);
    for (std::size_t i = 0; i + 1 < parts.size(); ++i)
        EXPECT_EQ(assembler.add(parts[i]), Assembler::Status::Incomplete);
    ASSERT_EQ(assembler.add(parts.back()), Assembler::Status::Complete);
    EXPECT_EQ(assembler.take(), big);
    EXPECT_EQ(assembler.add("small"), Assembler::Status::Complete);
    EXPECT_EQ(assembler.take(), QByteArray("small"));
}

TEST(Parts, RefuseOutOfOrderAndOversized) {
    const auto parts = splitMessage(QByteArray(2 * partBytes + 1, 'y'));
    Assembler assembler(Mesh::maxMessageBytes);
    EXPECT_EQ(assembler.add(parts[1]), Assembler::Status::Invalid);
    Assembler small(10);
    EXPECT_EQ(small.add(parts[0]), Assembler::Status::Invalid);
}

TEST(Invites, RoundTripWithAndWithoutTheRepository) {
    const QByteArray secret(32, '\x07');
    const QString url = QStringLiteral("git@github.com:someone/paper.git");
    const auto withUrl = parseInvite(inviteCodeFor(secret, url));
    ASSERT_TRUE(withUrl);
    EXPECT_EQ(withUrl->secret, secret);
    EXPECT_EQ(withUrl->repository, url);
    const auto bare = parseInvite(inviteCodeFor(secret, {}));
    ASSERT_TRUE(bare);
    EXPECT_TRUE(bare->repository.isEmpty());
    EXPECT_FALSE(parseInvite(QStringLiteral("peertype:short")));
    // Codes from when the app was called PeerTex still work.
    QString old = inviteCodeFor(secret, url);
    old.replace(QStringLiteral("peertype:"), QStringLiteral("peertex:"));
    ASSERT_TRUE(parseInvite(old));
    EXPECT_EQ(parseInvite(old)->repository, url);
    EXPECT_FALSE(parseInvite(QStringLiteral("hello")));
}

namespace {

DeviceKeys keysFor(char fill) {
    const QByteArray seed(32, fill);
    QByteArray publicKey(32, '\0'), secret(64, '\0');
    crypto_sign_seed_keypair(reinterpret_cast<unsigned char *>(publicKey.data()),
                             reinterpret_cast<unsigned char *>(secret.data()),
                             reinterpret_cast<const unsigned char *>(seed.constData()));
    return {seed, QByteArray(32, static_cast<char>(fill + 1)), publicKey};
}

// Two devices on two clones, meeting through a DHT node on this computer only.
class SessionTest : public peertype::testing::GitFixture {
  protected:
    dht::DhtRunner bootstrap;
    void SetUp() override {
        GitFixture::SetUp();
        ASSERT_GE(sodium_init(), 0);
        qputenv("PEERTYPE_DATA_DIR", temporary.filePath(QStringLiteral("data")).toUtf8());
        dht::DhtRunner::Config config;
        config.peer_discovery = false;
        config.peer_publish = false;
        bootstrap.run("127.0.0.1", "::1", "0", config);
    }
    void TearDown() override { bootstrap.join(); }
    NetworkConfig local() {
        NetworkConfig config;
        config.discovery.bootstrap_servers.push_back(
            {"127.0.0.1", bootstrap.getBoundPort(AF_INET)});
        return config;
    }
};

const typst::WorldOptions offline{false, {}, false};

} // namespace

TEST_F(SessionTest, TwoDevicesEditTogether) {
    commitFiles(clone, {{"main.typ", "Hello"}});
    Repository(clone).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                           QStringLiteral("main"));
    const QString other = cloneRemote(QStringLiteral("other"));
    project::Project ana(offline), ben(offline);
    ana.open(clone, {keysFor('a').signingPublic, QStringLiteral("Ana"), QStringLiteral("a@x"), 1});
    ben.open(other, {keysFor('b').signingPublic, QStringLiteral("Ben"), QStringLiteral("b@x"), 2});
    LiveSession anaSession(ana, keysFor('a')), benSession(ben, keysFor('b'));
    anaSession.setNetwork(local());
    benSession.setNetwork(local());
    const QString code = anaSession.start();
    ASSERT_TRUE(benSession.join(code));
    ASSERT_TRUE(waitUntil(
        [&] { return anaSession.people().size() == 1 && benSession.people().size() == 1; }, 60000))
        << anaSession.status().toStdString() << " / " << benSession.status().toStdString();
    ASSERT_TRUE(ana.edit(QStringLiteral("main.typ"), 5, 0, QStringLiteral(" from Ana")));
    ASSERT_TRUE(ben.edit(QStringLiteral("main.typ"), 0, 0, QStringLiteral("Ben: ")));
    ASSERT_TRUE(waitUntil(
        [&] {
            return ana.doc().texts() == ben.doc().texts() &&
                   ana.doc().text(QStringLiteral("main.typ")) ==
                       QStringLiteral("Ben: Hello from Ana");
        },
        30000))
        << ana.doc().text(QStringLiteral("main.typ"))->toStdString() << " / "
        << ben.doc().text(QStringLiteral("main.typ"))->toStdString();
    benSession.setCursor(QStringLiteral("main.typ"), 3, 3);
    EXPECT_TRUE(waitUntil([&] { return anaSession.cursors().size() == 1; }, 10000));
    benSession.leave();
    EXPECT_TRUE(waitUntil([&] { return anaSession.people().isEmpty(); }, 30000));
}

namespace {

QByteArray remoteLog(const QString &remote, const char *format) {
    return Repository(remote)
        .run({QStringLiteral("log"), QStringLiteral("--format=") + QString::fromUtf8(format),
              QStringLiteral("main")})
        .out.trimmed();
}

} // namespace

TEST_F(SessionTest, TheScribeCommitsPerAuthorAndMergesWithTheRemote) {
    commitFiles(clone, {{"main.typ", "Hello\nMiddle\nEnd\n"}});
    Repository(clone).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                           QStringLiteral("main"));
    const QString other = cloneRemote(QStringLiteral("other"));
    project::Project ana(offline), ben(offline);
    ana.open(clone, {keysFor('a').signingPublic, QStringLiteral("Ana"), QStringLiteral("a@x"), 1});
    ben.open(other, {keysFor('b').signingPublic, QStringLiteral("Ben"), QStringLiteral("b@x"), 2});
    LiveSession anaSession(ana, keysFor('a')), benSession(ben, keysFor('b'));
    Scribe anaScribe(ana, anaSession), benScribe(ben, benSession);
    for (Scribe *scribe : {&anaScribe, &benScribe})
        scribe->setIntervals(std::chrono::milliseconds(100), std::chrono::milliseconds(400));
    anaSession.setNetwork(local());
    benSession.setNetwork(local());
    ASSERT_TRUE(benSession.join(anaSession.start()));
    ASSERT_TRUE(waitUntil(
        [&] { return anaSession.people().size() == 1 && benSession.people().size() == 1; }, 60000));
    ASSERT_NE(anaScribe.isScribe(), benScribe.isScribe());

    ASSERT_TRUE(ana.edit(QStringLiteral("main.typ"), 0, 0, QStringLiteral("Ana was here. ")));
    ASSERT_TRUE(waitUntil([&] { return ben.doc().texts() == ana.doc().texts(); }, 10000));
    ASSERT_TRUE(ben.edit(QStringLiteral("main.typ"), 0, 0, QStringLiteral("Ben too. ")));
    ASSERT_TRUE(waitUntil([&] { return remoteLog(remote, "%an").startsWith("Ben\nAna"); }, 30000))
        << remoteLog(remote, "%an|%cn|%s").toStdString() << " / " << anaScribe.state().toStdString()
        << " / " << benScribe.state().toStdString();
    EXPECT_TRUE(Repository(remote).resolve(QStringLiteral("refs/heads/peertype/live/main")));
    const QByteArray committer = anaScribe.isScribe() ? "clone" : "other";
    EXPECT_TRUE(remoteLog(remote, "%cn").startsWith(committer + '\n' + committer));
    const QByteArray tip = *Repository(remote).resolve(QStringLiteral("main"));
    // The other device follows: its branch and its base move to the pushed commit.
    ASSERT_TRUE(waitUntil(
        [&] {
            return Repository(clone).resolve(QStringLiteral("main")) == tip &&
                   Repository(other).resolve(QStringLiteral("main")) == tip &&
                   ana.doc().base() == tip && ben.doc().base() == tip;
        },
        30000));

    // Someone outside the session pushes; the next squash merges it into the session.
    const QString third = cloneRemote(QStringLiteral("third"));
    commitFiles(third,
                {{"main.typ", "Ben too. Ana was here. Hello\nMiddle\nEnd, from outside.\n"}});
    Repository(third).push(QStringLiteral("origin"), QStringLiteral("refs/heads/main"),
                           QStringLiteral("main"));
    ASSERT_TRUE(ana.edit(QStringLiteral("main.typ"), 0, 0, QStringLiteral("Again. ")));
    const QString expected =
        QStringLiteral("Again. Ben too. Ana was here. Hello\nMiddle\nEnd, from outside.\n");
    ASSERT_TRUE(waitUntil(
        [&] {
            return ana.doc().text(QStringLiteral("main.typ")) == expected &&
                   ben.doc().text(QStringLiteral("main.typ")) == expected;
        },
        30000))
        << ana.doc().text(QStringLiteral("main.typ"))->toStdString() << " / "
        << anaScribe.state().toStdString() << " / " << benScribe.state().toStdString();
    EXPECT_TRUE(remoteLog(remote, "%s").startsWith("Merge changes from origin/main"));
}

int main(int argc, char **argv) {
    QCoreApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
