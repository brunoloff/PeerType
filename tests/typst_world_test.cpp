#include "typst/compiler.hpp"
#include "typst/formatting.hpp"
#include "wait.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSignalSpy>

#include <gtest/gtest.h>

using namespace peertype::typst;

namespace {

WorldOptions offline() { return {false, {}, false}; }

} // namespace

TEST(World, CompilesEditsAndRenders) {
    World world(offline());
    world.setText(QStringLiteral("main.typ"),
                  QStringLiteral("= Héllo\nFirst page\n#pagebreak()\nSecond"));
    const auto first = world.compile();
    ASSERT_EQ(first->pages().size(), 2U);
    EXPECT_FALSE(first->failed());
    EXPECT_NEAR(first->pages()[0].width, 595.28, 0.01);
    const QImage image = first->render(0, 1.0F);
    EXPECT_EQ(image.width(), 595);
    world.edit(QStringLiteral("main.typ"), 32, 38, QStringLiteral("Changed")); // "Second"
    const auto second = world.compile();
    ASSERT_EQ(second->pages().size(), 2U);
    EXPECT_EQ(second->pages()[0].hash, first->pages()[0].hash);
    EXPECT_NE(second->pages()[1].hash, first->pages()[1].hash);
    const auto pdf = world.pdf(*second);
    ASSERT_TRUE(pdf);
    EXPECT_TRUE(pdf->startsWith("%PDF"));
}

TEST(World, ReportsErrorsWithUtf16Positions) {
    World world(offline());
    world.setText(QStringLiteral("main.typ"), QStringLiteral("é #nope"));
    const auto result = world.compile();
    ASSERT_TRUE(result->failed());
    const Diagnostic &error = result->diagnostics().front();
    EXPECT_EQ(error.path, QStringLiteral("main.typ"));
    EXPECT_EQ(error.start, 3);
    EXPECT_EQ(error.end, 7);
}

TEST(World, PlacesCaretsOnThePages) {
    World world(offline());
    world.setText(QStringLiteral("main.typ"), QStringLiteral("Hello\n#pagebreak()\nworld"));
    const auto result = world.compile();
    const std::vector<Caret> first = result->carets(QStringLiteral("main.typ"), 2);
    const std::vector<Caret> second = result->carets(QStringLiteral("main.typ"), 23);
    ASSERT_EQ(first.size(), 1U);
    ASSERT_EQ(second.size(), 1U);
    EXPECT_EQ(first[0].page, 0U);
    EXPECT_EQ(second[0].page, 1U);
    EXPECT_TRUE(first[0].exact);
    EXPECT_GT(first[0].height, 0);
    EXPECT_TRUE(result->carets(QStringLiteral("main.typ"), -1).empty());
    EXPECT_TRUE(result->carets(QStringLiteral("missing.typ"), 0).empty());
}

TEST(World, DrawsSelectionsAndFindsPositionsOnThePages) {
    World world(offline());
    world.setText(QStringLiteral("main.typ"), QStringLiteral("Hello world"));
    const auto result = world.compile();
    const std::vector<Area> areas = result->selection(QStringLiteral("main.typ"), 0, 5);
    ASSERT_EQ(areas.size(), 1U);
    EXPECT_GT(areas[0].width, 0);
    EXPECT_TRUE(result->selection(QStringLiteral("main.typ"), 3, 3).empty());
    const auto position =
        result->positionAt(0, areas[0].x + areas[0].width - 0.5, areas[0].y + areas[0].height / 2);
    ASSERT_TRUE(position);
    EXPECT_EQ(position->path, QStringLiteral("main.typ"));
    EXPECT_EQ(position->position, 5); // after "Hello"
    EXPECT_TRUE(position->exact);
    EXPECT_FALSE(result->positionAt(3, 0, 0));
}

TEST(Formatting, ReportsStylesAndMakesEdits) {
    const QString text = QStringLiteral("é *bold* word");
    EXPECT_TRUE(stylesAt(text, 4).bold);
    EXPECT_FALSE(stylesAt(text, 10).bold);
    EXPECT_EQ(stylesAt(QStringLiteral("#let x = 1"), 6).mode, TextMode::Code);
    const auto edit = formatEdit(text, 9, 13, FormatCommand::Italic);
    ASSERT_TRUE(edit);
    EXPECT_EQ(edit->text, QStringLiteral("_word_"));
    EXPECT_EQ(edit->start, 9);
    EXPECT_EQ(edit->selectionStart, 10);
    const auto heading = formatEdit(QStringLiteral("Title"), 2, 2, FormatCommand::Heading, 2);
    ASSERT_TRUE(heading);
    EXPECT_EQ(heading->text, QStringLiteral("== Title"));
    EXPECT_FALSE(formatEdit(QStringLiteral("#let x = 1"), 6, 6, FormatCommand::Bold));
}

TEST(World, RefusesBadPaths) {
    World world(offline());
    EXPECT_THROW(world.setText(QStringLiteral("../x.typ"), {}), EngineError);
    EXPECT_THROW(world.edit(QStringLiteral("missing.typ"), 0, 0, {}), EngineError);
}

TEST(World, HighlightsHeadings) {
    const auto highlights = World::highlight(QStringLiteral("= Title\n// note"));
    ASSERT_FALSE(highlights.empty());
    EXPECT_EQ(highlights.front().start, 0);
}

TEST(Compiler, CompilesOnItsThreadWithTheEditsMadeBefore) {
    Compiler compiler(offline());
    QSignalSpy spy(&compiler, &Compiler::compiled);
    compiler.setText(QStringLiteral("main.typ"), QStringLiteral("Hello"));
    compiler.requestCompile();
    compiler.edit(QStringLiteral("main.typ"), 5, 5, QStringLiteral(" world"));
    compiler.requestCompile();
    ASSERT_TRUE(spy.wait(20000));
    const auto result = spy.takeFirst().at(0).value<std::shared_ptr<Result>>();
    EXPECT_EQ(result->pages().size(), 1U);
    EXPECT_FALSE(spy.wait(300)); // the two requests made one compile
    bool done = false;
    compiler.withWorld([](World &, const Result *latest) { return latest != nullptr; },
                       [&done](bool hadResult) { done = hadResult; });
    EXPECT_TRUE(peertype::testing::waitUntil([&done] { return done; }));
}

// Without waiting for a pause in typing: well under the 150 ms PeerType used to wait.
TEST(Compiler, CompilesWithoutWaiting) {
    Compiler compiler(offline());
    QSignalSpy spy(&compiler, &Compiler::compiled);
    compiler.setText(QStringLiteral("main.typ"), QStringLiteral("Hello"));
    compiler.requestCompile();
    ASSERT_TRUE(spy.wait(20000)); // the first loads the fonts
    QElapsedTimer elapsed;
    elapsed.start();
    compiler.edit(QStringLiteral("main.typ"), 5, 5, QStringLiteral("!"));
    compiler.requestCompile();
    ASSERT_TRUE(spy.wait(20000));
    EXPECT_LT(elapsed.elapsed(), 120);
}

TEST(Compiler, ReportsEngineFailures) {
    Compiler compiler(offline());
    QSignalSpy spy(&compiler, &Compiler::engineFailed);
    compiler.edit(QStringLiteral("missing.typ"), 0, 0, QStringLiteral("x"));
    EXPECT_TRUE(spy.wait(20000));
}

int main(int argc, char **argv) {
    QCoreApplication application(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
