#include "git_fixture.hpp"
#include "project/commit_diff.hpp"

using namespace peertype;
using peertype::testing::GitFixture;
using Change = project::FileDiff::Change;

namespace {

const project::FileDiff &find(const std::vector<project::FileDiff> &diffs, const char *path) {
    const auto found = std::find_if(diffs.begin(), diffs.end(), [path](const auto &diff) {
        return diff.path == QString::fromUtf8(path);
    });
    EXPECT_NE(found, diffs.end()) << path;
    return *found;
}

} // namespace

TEST_F(GitFixture, AFirstCommitListsItsFilesBySize) {
    const QByteArray first = commitFiles(
        clone, {{"doc/main.typ", "= Title\nwords\n"}, {"doc/logo.png", std::string(2048, 'x')}});
    const auto diffs =
        project::commitDiff(git::Repository(clone), QStringLiteral("doc"), {}, first);
    ASSERT_EQ(diffs.size(), 2U);
    const project::FileDiff &main = find(diffs, "main.typ");
    EXPECT_EQ(main.change, Change::Added);
    EXPECT_EQ(main.bytes, 14);
    EXPECT_TRUE(main.lines.empty()); // not read, nor shown line by line
    EXPECT_EQ(find(diffs, "logo.png").bytes, 2048);
}

TEST_F(GitFixture, ChangedTextsShowTheirLinesAndTheRestTheirSize) {
    const QByteArray first = commitFiles(
        clone, {{"main.typ", "a\nb\n"}, {"same.typ", "s"}, {"old.typ", "o"}, {"fig.png", "1"}});
    QFile::remove(QDir(clone).filePath(QStringLiteral("old.typ")));
    const QByteArray second =
        commitFiles(clone, {{"main.typ", "a\nc\n"}, {"fig.png", "22"}, {"new.bib", "@b{}"}});
    const auto diffs = project::commitDiff(git::Repository(clone), {}, first, second);
    ASSERT_EQ(diffs.size(), 4U); // same.typ did not change
    const project::FileDiff &main = find(diffs, "main.typ");
    EXPECT_EQ(main.change, Change::Modified);
    EXPECT_EQ(main.added, 1);
    EXPECT_EQ(main.removed, 1);
    EXPECT_EQ(main.bytes, -1);
    EXPECT_FALSE(main.lines.empty());
    EXPECT_EQ(find(diffs, "old.typ").change, Change::Removed);
    EXPECT_EQ(find(diffs, "new.bib").change, Change::Added);
    const project::FileDiff &figure = find(diffs, "fig.png");
    EXPECT_EQ(figure.change, Change::Modified);
    EXPECT_EQ(figure.bytes, 2);
    EXPECT_TRUE(figure.lines.empty());
}
