#include "git_fixture.hpp"
#include "project/authorship.hpp"
#include "project/history.hpp"
#include "project/settings_store.hpp"

#include <QTimeZone>

using namespace peertype;
using namespace peertype::project;
using peertype::testing::GitFixture;

TEST(Authorship, LinesTakeTheirLatestWriter) {
    Authorship authorship;
    const int ana = authorship.person({QStringLiteral("Ana"), QStringLiteral("a@x")});
    const int ben = authorship.person({QStringLiteral("Ben"), QStringLiteral("b@x")});
    EXPECT_EQ(authorship.person({QStringLiteral("Ana"), QStringLiteral("a@x")}), ana);
    QString text = QStringLiteral("one\ntwo\nthree\n");
    authorship.reset(QStringLiteral("f"), text, {ana, -1, ana});
    EXPECT_EQ(authorship.lineAuthors(QStringLiteral("f"), text), (std::vector<int>{ana, -1, ana}));
    authorship.apply(
        {doc::FileChange::Kind::Edited, QStringLiteral("f"), 4, 0, QStringLiteral("2 ")}, ben);
    text.insert(4, QStringLiteral("2 "));
    authorship.apply({doc::FileChange::Kind::Edited, QStringLiteral("f"), 10, 1, {}},
                     ben); // "three" -> "hree"
    text.remove(10, 1);
    EXPECT_EQ(authorship.lineAuthors(QStringLiteral("f"), text), (std::vector<int>{ana, ben, ben}));
    authorship.apply(
        {doc::FileChange::Kind::Edited, QStringLiteral("f"), 0, 0, QStringLiteral("new\n")}, -1);
    text.prepend(QStringLiteral("new\n"));
    EXPECT_EQ(authorship.lineAuthors(QStringLiteral("f"), text).front(), -1);
    EXPECT_EQ(personColor(QStringLiteral("x"), QStringLiteral("A@X ")),
              personColor(QStringLiteral("y"), QStringLiteral("a@x")));
}

TEST_F(GitFixture, LogAndBlameReadTheRepository) {
    commitFiles(clone, {{"main.typ", "a\nb\n"}});
    const git::Repository repository(clone);
    const QByteArray tree =
        repository.writeTree({{QStringLiteral("main.typ"),
                               {QStringLiteral("100644"), repository.writeBlob("a\nB\nc\n")}}});
    const QByteArray second =
        repository.commit({tree,
                           {*repository.resolve(QStringLiteral("HEAD"))},
                           QStringLiteral("Edit main.typ"),
                           {QStringLiteral("Ana"), QStringLiteral("ana@x")},
                           {QStringLiteral("Scribe"), QStringLiteral("s@x")}});
    const auto commits = repository.log(QString::fromLatin1(second), 10);
    ASSERT_EQ(commits.size(), 2U);
    EXPECT_EQ(commits[0].author.name, QStringLiteral("Ana"));
    EXPECT_EQ(commits[0].committer.name, QStringLiteral("Scribe"));
    EXPECT_EQ(commits[0].added, 2);
    EXPECT_EQ(commits[0].removed, 1);
    EXPECT_EQ(commits[0].files, QStringList{QStringLiteral("main.typ")});
    EXPECT_TRUE(madeByScribe(commits[0]));
    EXPECT_FALSE(madeByScribe(commits[1]));
    const auto blame = repository.blame(second, QStringLiteral("main.typ"));
    ASSERT_EQ(blame.size(), 3U);
    EXPECT_EQ(blame[0].name, QStringLiteral("clone"));
    EXPECT_EQ(blame[1].email, QStringLiteral("ana@x"));
    EXPECT_EQ(repository.countAhead(commits[1].hash, second), 1);
    EXPECT_EQ(repository.remoteUrl(QStringLiteral("origin")), remote);
    EXPECT_TRUE(repository.log(QStringLiteral("refs/heads/none"), 5).empty());
}

TEST(History, GroupsPushesAndLabelsTimes) {
    const QDateTime now(QDate(2026, 11, 27), QTime(15, 0), QTimeZone::UTC);
    const auto at = [&](int minutesAgo) {
        return now.addSecs(-60 * minutesAgo).toSecsSinceEpoch();
    };
    git::CommitInfo suhail{"b",
                           {"a"},
                           {QStringLiteral("Suhail"), QStringLiteral("s@x")},
                           {QStringLiteral("Ana"), QStringLiteral("a@x")},
                           at(58),
                           at(58),
                           QStringLiteral("Edit notes.typ"),
                           4,
                           1,
                           {}};
    git::CommitInfo ana{"a",
                        {"z"},
                        {QStringLiteral("Ana"), QStringLiteral("a@x2")},
                        {QStringLiteral("Ana"), QStringLiteral("a@x")},
                        at(58),
                        at(58),
                        QStringLiteral("Edit 3 files"),
                        22,
                        9,
                        {}};
    git::CommitInfo bruno{"z",
                          {},
                          {QStringLiteral("Bruno"), QStringLiteral("b@x")},
                          {QStringLiteral("Bruno"), QStringLiteral("b@x")},
                          at(200),
                          at(200),
                          QStringLiteral("Fix typo"),
                          1,
                          1,
                          {}};
    const auto groups = groupHistory({suhail, ana, bruno}, now);
    ASSERT_EQ(groups.size(), 2U);
    EXPECT_EQ(groups[0].commits.size(), 2U);
    EXPECT_EQ(groups[0].title, QStringLiteral("Today, 14:02 · pushed by Ana"));
    EXPECT_EQ(groups[1].title, QStringLiteral("Today, 11:40 · committed with git"));
    EXPECT_EQ(timeLabel(at(60 * 24), now), QStringLiteral("Yesterday, 15:00"));
}

TEST(History, DiffsTextsPerFile) {
    const auto diffs = diffTexts({{QStringLiteral("a.typ"), QStringLiteral("x\ny\n")},
                                  {QStringLiteral("gone.typ"), QStringLiteral("g\n")}},
                                 {{QStringLiteral("a.typ"), QStringLiteral("x\nY\n")},
                                  {QStringLiteral("new.typ"), QStringLiteral("n\n")}});
    ASSERT_EQ(diffs.size(), 3U);
    EXPECT_EQ(diffs[0].path, QStringLiteral("a.typ"));
    EXPECT_EQ(diffs[0].added, 1);
    EXPECT_EQ(diffs[0].removed, 1);
    EXPECT_EQ(diffs[1].removed, 1);
    EXPECT_EQ(diffs[2].added, 1);
}

TEST(Settings, RoundTripAndClamp) {
    QTemporaryDir folder;
    Settings settings;
    settings.name = QStringLiteral("Ana");
    settings.autosaveSeconds = 45;
    settings.authorMargin = false;
    settings.cursorsInPages = false;
    settings.oneSide = true;
    settings.pagesWindow = true;
    saveSettings(folder.path(), settings);
    EXPECT_EQ(loadSettings(folder.path()), settings);
    EXPECT_EQ(loadSettings(folder.filePath(QStringLiteral("none"))), Settings());
    QFile file(folder.filePath(QStringLiteral("settings.json")));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(R"({"editorFontSize": 500})");
    file.close();
    EXPECT_EQ(loadSettings(folder.path()).editorFontSize, 32);
}

TEST(Settings, RecentsKeepTheNewestTen) {
    QTemporaryDir folder;
    for (int i = 0; i < 12; ++i)
        rememberRecent(folder.path(), QStringLiteral("/p") + QString::number(i), i);
    rememberRecent(folder.path(), QStringLiteral("/p5"), 100);
    const auto recents = loadRecents(folder.path());
    ASSERT_EQ(recents.size(), 10U);
    EXPECT_EQ(recents.front().path, QStringLiteral("/p5"));
    EXPECT_EQ(recents[1].path, QStringLiteral("/p11"));
}

TEST(Settings, MainFilesAreRememberedPerProject) {
    QTemporaryDir folder;
    EXPECT_EQ(loadMainFile(folder.path(), QStringLiteral("/p/a")), QString());
    saveMainFile(folder.path(), QStringLiteral("/p/a"), QStringLiteral("book.typ"));
    saveMainFile(folder.path(), QStringLiteral("/p/b"), QStringLiteral("main.typ"));
    saveMainFile(folder.path(), QStringLiteral("/p/a"), QStringLiteral("thesis.typ"));
    EXPECT_EQ(loadMainFile(folder.path(), QStringLiteral("/p/a")), QStringLiteral("thesis.typ"));
    EXPECT_EQ(loadMainFile(folder.path(), QStringLiteral("/p/b")), QStringLiteral("main.typ"));
    EXPECT_THROW(
        saveMainFile(QStringLiteral("/proc/none"), QStringLiteral("/p/a"), QStringLiteral("x.typ")),
        std::runtime_error);
}
