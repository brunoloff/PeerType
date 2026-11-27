#include "doc/attribution.hpp"
#include "git_fixture.hpp"
#include "project/folder_files.hpp"
#include "project/project.hpp"
#include "wait.hpp"

#include <QFileInfo>
#include <QSignalSpy>

using namespace peertype;
using peertype::testing::GitFixture;

namespace {

const doc::ClientInfo me{QByteArray(32, 'm'), QStringLiteral("Me"), QStringLiteral("me@x"), 1};
const typst::WorldOptions offline{false, {}, false};

QString read(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void write(const QString &path, const QByteArray &content) {
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(content);
}

} // namespace

TEST_F(GitFixture, ProjectStartsFromTheCommitAndCountsTheWorkingTreeAsLocal) {
    const QByteArray head = commitFiles(clone, {{"main.typ", "= Hi\n"}, {"logo.png", "\x89PNG"}});
    write(QDir(clone).filePath(QStringLiteral("main.typ")), "= Hi there\n");
    project::Project project(offline);
    project.open(clone, me);
    EXPECT_EQ(project.origin().commit, head);
    EXPECT_EQ(project.doc().base(), head);
    EXPECT_EQ(*project.doc().text(QStringLiteral("main.typ")), QStringLiteral("= Hi there\n"));
    EXPECT_TRUE(project.binaries().contains(QStringLiteral("logo.png")));
    EXPECT_FALSE(project.unsaved());
    // The working tree's change is attributed to this device.
    doc::ProjectDoc fresh;
    ASSERT_TRUE(fresh.apply(doc::ProjectDoc::seedUpdate(head, project.origin().texts)));
    const auto stages = doc::attributedStages(project.doc(), fresh.snapshot());
    ASSERT_EQ(stages.size(), 1U);
    EXPECT_EQ(stages[0].author.name, QStringLiteral("Me"));
}

TEST_F(GitFixture, ProjectEditsCompileAndSave) {
    commitFiles(clone, {{"main.typ", "Hello"}});
    project::Project project(offline);
    QSignalSpy compiled(&project.compiler(), &typst::Compiler::compiled);
    project.open(clone, me);
    ASSERT_TRUE(compiled.wait(20000));
    EXPECT_TRUE(project.edit(QStringLiteral("main.typ"), 5, 0, QStringLiteral(" world")));
    EXPECT_FALSE(project.edit(QStringLiteral("main.typ"), 99, 0, QStringLiteral("!")));
    EXPECT_TRUE(project.addFile(QStringLiteral("ch/one.typ"), QStringLiteral("One")));
    EXPECT_FALSE(project.addFile(QStringLiteral("../evil.typ"), {}));
    EXPECT_TRUE(project.unsaved());
    project.save();
    EXPECT_FALSE(project.unsaved());
    EXPECT_EQ(read(QDir(clone).filePath(QStringLiteral("main.typ"))),
              QStringLiteral("Hello world"));
    EXPECT_EQ(read(QDir(clone).filePath(QStringLiteral("ch/one.typ"))), QStringLiteral("One"));
    EXPECT_TRUE(project.removeFile(QStringLiteral("ch/one.typ")));
    project.save();
    EXPECT_FALSE(QFile::exists(QDir(clone).filePath(QStringLiteral("ch/one.typ"))));
    ASSERT_TRUE(compiled.wait(20000));
}

TEST_F(GitFixture, RemoteChangesReachTheProjectsEditors) {
    commitFiles(clone, {{"main.typ", "Hello"}});
    project::Project ana(offline), ben(offline);
    ana.open(clone, me);
    ben.open(clone, {QByteArray(32, 'b'), QStringLiteral("Ben"), QStringLiteral("ben@x"), 2});
    QSignalSpy changes(&ben, &project::Project::fileChanged);
    ASSERT_TRUE(ana.edit(QStringLiteral("main.typ"), 0, 0, QStringLiteral(">")));
    ASSERT_TRUE(ben.applyRemote(ana.doc().update(ben.doc().stateVector())));
    ASSERT_EQ(changes.size(), 1);
    EXPECT_EQ(*ben.doc().text(QStringLiteral("main.typ")), QStringLiteral(">Hello"));
    EXPECT_FALSE(ben.applyRemote(QByteArray("\xff\xff\xff", 3)));
}

TEST_F(GitFixture, EditsFromOtherProgramsBecomeLocalEditsMergedWithTheSession) {
    commitFiles(clone, {{"main.typ", "one\ntwo\nthree\n"}});
    project::Project project(offline);
    project.open(clone, me);
    QSignalSpy editors(&project, &project::Project::fileChanged);
    QSignalSpy local(&project, &project::Project::editedLocally);
    ASSERT_TRUE(project.edit(QStringLiteral("main.typ"), 0, 3, QStringLiteral("ONE")));
    write(QDir(clone).filePath(QStringLiteral("main.typ")), "one\ntwo\nTHREE\n");
    ASSERT_TRUE(peertype::testing::waitUntil([&] {
        return project.doc().text(QStringLiteral("main.typ")) ==
               QStringLiteral("ONE\ntwo\nTHREE\n");
    })) << project.doc().text(QStringLiteral("main.typ"))->toStdString();
    EXPECT_GE(editors.size(), 1);
    EXPECT_GE(local.size(), 2);
    // Saving afterwards writes the merged text, and that write is not taken as another change.
    project.save();
    EXPECT_EQ(read(QDir(clone).filePath(QStringLiteral("main.typ"))),
              QStringLiteral("ONE\ntwo\nTHREE\n"));
}

TEST(Project, OpensFoldersOutsideRepositories) {
    QTemporaryDir folder;
    write(folder.filePath(QStringLiteral("doc.typ")), "Text");
    project::Project project(offline);
    project.open(folder.path(), me);
    EXPECT_TRUE(project.origin().commit.isEmpty());
    EXPECT_EQ(project.mainFile(), QStringLiteral("doc.typ"));
    EXPECT_THROW(project.open(folder.filePath(QStringLiteral("missing")), me),
                 project::ProjectError);
}

// The main file asked for is compiled from the start: no compile of another file comes first.
TEST(Project, OpensWithTheMainFileAskedFor) {
    QTemporaryDir folder;
    write(folder.filePath(QStringLiteral("a-figure.typ")), "Figure");
    write(folder.filePath(QStringLiteral("thesis.typ")), "Thesis");
    project::Project project(offline);
    QSignalSpy compiled(&project.compiler(), &typst::Compiler::compiled);
    project.open(folder.path(), me, QStringLiteral("thesis.typ"));
    EXPECT_EQ(project.mainFile(), QStringLiteral("thesis.typ"));
    ASSERT_TRUE(compiled.wait(20000));
    const auto first = compiled.takeFirst().at(0).value<std::shared_ptr<typst::Result>>();
    EXPECT_EQ(first->mainFile(), QStringLiteral("thesis.typ"));
    // A file that is not there: the usual choice.
    project.open(folder.path(), me, QStringLiteral("gone.typ"));
    EXPECT_EQ(project.mainFile(), QStringLiteral("a-figure.typ"));
}

TEST(Project, TakesImagesWhileOpen) {
    QTemporaryDir folder;
    write(folder.filePath(QStringLiteral("main.typ")), "#image(\"images/dot.svg\")");
    project::Project project(offline);
    project.open(folder.path(), me);
    const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' width='4' height='4'/>";
    EXPECT_TRUE(project.addBinary(QStringLiteral("images/dot.svg"), svg));
    EXPECT_TRUE(QFileInfo::exists(folder.filePath(QStringLiteral("images/dot.svg"))));
    EXPECT_EQ(project.binaries().at(QStringLiteral("images/dot.svg")), svg);
    EXPECT_FALSE(project.addBinary(QStringLiteral("../outside.png"), svg));
    EXPECT_FALSE(project.addBinary(QStringLiteral("notes.typ"), svg));
    QSignalSpy compiled(&project.compiler(), &typst::Compiler::compiled);
    project.compiler().requestCompile();
    ASSERT_TRUE(compiled.wait(20000));
    EXPECT_FALSE(compiled.takeFirst().at(0).value<std::shared_ptr<typst::Result>>()->failed());
}

int main(int argc, char **argv) {
    QCoreApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

// PR-17: committed dot files (.gitignore, .github/...) are not the project's: they are neither
// read into it nor counted as removed by this device, so commits keep them.
TEST_F(GitFixture, HiddenCommittedFilesAreLeftAlone) {
    const QByteArray head = commitFiles(clone, {{"main.typ", "= Hi\n"},
                                                {".gitignore", "build/\n"},
                                                {".github/ci.yml", "on: push\n"},
                                                {"notes/.draft.typ", "x\n"}});
    project::Project project(offline);
    project.open(clone, me);
    EXPECT_EQ(project.origin().commit, head);
    EXPECT_FALSE(project.paths().contains(QStringLiteral(".gitignore")));
    EXPECT_FALSE(project.paths().contains(QStringLiteral(".github/ci.yml")));
    EXPECT_FALSE(project.paths().contains(QStringLiteral("notes/.draft.typ")));
    EXPECT_TRUE(project.paths().contains(QStringLiteral("main.typ")));
    // Nothing changed: no stage, so no commit would remove them.
    doc::ProjectDoc fresh;
    ASSERT_TRUE(fresh.apply(doc::ProjectDoc::seedUpdate(head, project.origin().texts)));
    EXPECT_TRUE(doc::attributedStages(project.doc(), fresh.snapshot()).empty());
    EXPECT_FALSE(project.unsaved());
}

TEST(FolderFiles, HiddenPathsHaveAPartStartingWithADot) {
    EXPECT_TRUE(project::isHiddenPath(QStringLiteral(".gitignore")));
    EXPECT_TRUE(project::isHiddenPath(QStringLiteral(".github/workflows/ci.yml")));
    EXPECT_TRUE(project::isHiddenPath(QStringLiteral("notes/.draft.typ")));
    EXPECT_FALSE(project::isHiddenPath(QStringLiteral("main.typ")));
    EXPECT_FALSE(project::isHiddenPath(QStringLiteral("chapter/one.typ")));
    EXPECT_FALSE(project::isHiddenPath(QStringLiteral("a.b/c.typ")));
}

// PR-15, PR-16: text-named files that are not UTF-8, hold NUL or are too big go as binaries.
TEST(FolderFiles, ClassifiesTextsAndBinaries) {
    const project::Binaries files{
        {QStringLiteral("main.typ"), QByteArray("= Hi\n")},
        {QStringLiteral("logo.png"), QByteArray("\x89PNG")},
        {QStringLiteral("latin1.typ"), QByteArray("caf\xe9\n")},
        {QStringLiteral("nul.txt"), QByteArray("a\0b", 3)},
        {QStringLiteral("big.txt"), QByteArray(project::maxTextBytes + 1, 'x')},
        {QStringLiteral("limit.txt"), QByteArray(project::maxTextBytes, 'x')}};
    const project::FolderFiles split = project::classify(files);
    EXPECT_TRUE(split.texts.contains(QStringLiteral("main.typ")));
    EXPECT_TRUE(split.texts.contains(QStringLiteral("limit.txt")));
    for (const char *binary : {"logo.png", "latin1.typ", "nul.txt", "big.txt"})
        EXPECT_TRUE(split.binaries.contains(QString::fromLatin1(binary))) << binary;
    EXPECT_EQ(split.texts.size() + split.binaries.size(), files.size());
}

// HI-08: a restored text is this device's edit that the editors are told of (unlike their own).
TEST_F(GitFixture, ReplacedTextsReachTheEditorsAsLocalEdits) {
    commitFiles(clone, {{"main.typ", "= Old\n\nText.\n"}});
    project::Project project(offline);
    project.open(clone, me);
    QSignalSpy told(&project, &project::Project::fileChanged);
    QSignalSpy local(&project, &project::Project::editedLocally);
    EXPECT_TRUE(project.edit(QStringLiteral("main.typ"), 2, 3, QStringLiteral("New")));
    EXPECT_EQ(told.count(), 0); // the editor made it
    EXPECT_TRUE(
        project.replaceText(QStringLiteral("main.typ"), QStringLiteral("= Old\n\nText.\n")));
    EXPECT_EQ(told.count(), 1);
    EXPECT_EQ(local.count(), 2);
    EXPECT_EQ(*project.doc().text(QStringLiteral("main.typ")), QStringLiteral("= Old\n\nText.\n"));
    EXPECT_TRUE(
        project.replaceText(QStringLiteral("main.typ"), QStringLiteral("= Old\n\nText.\n")));
    EXPECT_EQ(told.count(), 1); // no change, nothing said
    EXPECT_FALSE(project.replaceText(QStringLiteral("missing.typ"), QStringLiteral("x")));
}
