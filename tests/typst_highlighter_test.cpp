#include "ui/typst_highlighter.hpp"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>

#include <gtest/gtest.h>

using namespace peertype;

namespace {

// Lets the parse on the pool thread finish and its colours arrive, for up to two seconds.
bool waitFor(const std::function<bool()> &done) {
    const QDeadlineTimer deadline(2000);
    while (!done() && !deadline.hasExpired())
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    return done();
}

bool coloured(const QTextBlock &block) { return !block.layout()->formats().isEmpty(); }

} // namespace

TEST(TypstHighlighter, ColoursTheTextOnceItIsParsed) {
    QTextDocument document;
    document.setPlainText(QStringLiteral("= Title\nplain words"));
    new ui::TypstHighlighter(&document);
    EXPECT_TRUE(waitFor([&] { return coloured(document.firstBlock()); }));
    EXPECT_FALSE(coloured(document.lastBlock())); // plain text keeps the default ink
}

TEST(TypstHighlighter, TheColoursFollowTheLatestEdit) {
    QTextDocument document;
    document.setPlainText(QStringLiteral("plain\nwords"));
    new ui::TypstHighlighter(&document);
    QTextCursor cursor(&document);
    cursor.insertText(QStringLiteral("= ")); // a heading now
    QTextCursor last(document.lastBlock());
    last.insertText(QStringLiteral("#")); // edited again before the first parse is back
    EXPECT_TRUE(waitFor([&] { return coloured(document.firstBlock()); }));
    EXPECT_TRUE(waitFor([&] { return coloured(document.lastBlock()); }));
}

TEST(TypstHighlighter, ReplacingAllTheTextColoursTheNewText) {
    QTextDocument document;
    document.setPlainText(QStringLiteral("= Old title"));
    new ui::TypstHighlighter(&document);
    ASSERT_TRUE(waitFor([&] { return coloured(document.firstBlock()); }));
    // Another file opened in the same editor: all its text at once.
    document.setPlainText(QStringLiteral("plain\n= New title"));
    EXPECT_TRUE(waitFor([&] { return coloured(document.lastBlock()); }));
    EXPECT_FALSE(coloured(document.firstBlock()));
}
