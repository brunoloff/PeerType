#include "text/bibtex.hpp"
#include "text/labels.hpp"

#include <gtest/gtest.h>

using namespace peertype::text;

TEST(BibTeX, ReadsKeysTitlesAuthorsAndYears) {
    const QString text = QStringLiteral(
        "@string{x = \"y\"}\n"
        "@article{knuth84,\n  author = {Donald E. Knuth},\n  title = {Literate {P}rogramming},\n"
        "  year = 1984,\n}\n"
        "% a comment\n"
        "@Book{lamport, title = \"LaTeX\", author = \"Leslie Lamport\", year = {1994}}\n"
        "@misc{broken");
    const std::vector<BibEntry> entries = bibEntries(text);
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0], (BibEntry{QStringLiteral("knuth84"), QStringLiteral("article"),
                                    QStringLiteral("Literate Programming"),
                                    QStringLiteral("Donald E. Knuth"), QStringLiteral("1984")}));
    EXPECT_EQ(entries[1].key, QStringLiteral("lamport"));
    EXPECT_EQ(entries[1].type, QStringLiteral("book"));
    EXPECT_EQ(entries[1].year, QStringLiteral("1994"));
    EXPECT_TRUE(bibEntries(QString()).empty());
}

TEST(Labels, NamesThatCanBeLabels) {
    EXPECT_TRUE(isLabelName(QStringLiteral("fig:plot-2")));
    EXPECT_TRUE(isLabelName(QStringLiteral("x")));
    EXPECT_FALSE(isLabelName(QStringLiteral("")));
    EXPECT_FALSE(isLabelName(QStringLiteral("ends.")));
    EXPECT_FALSE(isLabelName(QStringLiteral("two words")));
}

TEST(Labels, RenamesTheLabelAndItsReferences) {
    const QString text = QStringLiteral(
        "= Intro <intro>\nSee @intro. And @intro[Ch.], #ref(<intro>), @intro-2, a@intro, @introx");
    const std::vector<TextEdit> edits =
        labelRenames(text, QStringLiteral("intro"), QStringLiteral("start"));
    ASSERT_EQ(edits.size(), 4U);
    QString renamed = text;
    for (auto it = edits.rbegin(); it != edits.rend(); ++it)
        renamed.replace(it->start, it->end - it->start, it->text);
    EXPECT_EQ(renamed, QStringLiteral("= Intro <start>\nSee @start. And @start[Ch.], "
                                      "#ref(<start>), @intro-2, a@intro, @introx"));
    EXPECT_TRUE(labelRenames(text, QStringLiteral("intro"), QStringLiteral("bad name")).empty());
}
