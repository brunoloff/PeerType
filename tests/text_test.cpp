#include "text/conflicts.hpp"
#include "text/line_diff.hpp"
#include "text/outline.hpp"

#include <gtest/gtest.h>

using namespace peertype::text;
using Kind = DiffLine::Kind;

namespace {

QString apply(const std::vector<DiffLine> &lines, bool after) {
    QString out;
    for (const DiffLine &line : lines)
        if (line.kind == Kind::Same ||
            (after ? line.kind == Kind::Added : line.kind == Kind::Removed))
            out += line.text + QLatin1Char('\n');
    return out;
}

} // namespace

TEST(LineDiff, RebuildsBothSidesWithLineNumbers) {
    const QString a = QStringLiteral("one\ntwo\nthree\nfour\n");
    const QString b = QStringLiteral("zero\none\nTWO\nthree\n");
    const auto lines = diffLines(a, b);
    EXPECT_EQ(apply(lines, false), a);
    EXPECT_EQ(apply(lines, true), b);
    const DiffCounts counts = countChanges(a, b);
    EXPECT_EQ(counts.added, 2);
    EXPECT_EQ(counts.removed, 2);
    for (const DiffLine &line : lines) {
        if (line.kind != Kind::Added) {
            EXPECT_EQ(splitLines(a)[line.oldLine - 1], line.text);
        }
        if (line.kind != Kind::Removed) {
            EXPECT_EQ(splitLines(b)[line.newLine - 1], line.text);
        }
    }
}

TEST(LineDiff, HandlesEmptySidesAndContext) {
    EXPECT_EQ(diffLines({}, QStringLiteral("a\nb\n")).size(), 2U);
    EXPECT_EQ(diffLines(QStringLiteral("a\n"), {}).front().kind, Kind::Removed);
    EXPECT_TRUE(diffLines(QStringLiteral("x\n"), QStringLiteral("x\n")).front().kind == Kind::Same);
    QString many;
    for (int i = 0; i < 20; ++i)
        many += QString::number(i) + QLatin1Char('\n');
    QString changed = many;
    changed.replace(QStringLiteral("\n10\n"), QStringLiteral("\nten\n"));
    EXPECT_EQ(withContext(diffLines(many, changed), 2).size(), 6U);
}

TEST(Conflicts, FindsBlocksAndResolves) {
    const QString text =
        QStringLiteral("a\n<<<<<<< This session (Ana)\nours\n=======\ntheirs\n>>>>>>> origin/main "
                       "(Bruno, 11:40)\nb\n");
    const auto conflicts = findConflicts(text);
    ASSERT_EQ(conflicts.size(), 1U);
    const Conflict &c = conflicts.front();
    EXPECT_EQ(c.oursLabel, QStringLiteral("This session (Ana)"));
    EXPECT_EQ(c.theirsLabel, QStringLiteral("origin/main (Bruno, 11:40)"));
    EXPECT_EQ(c.line, 2);
    EXPECT_EQ(text.left(c.start) + resolved(c, Resolution::Both) + text.mid(c.end),
              QStringLiteral("a\nours\ntheirs\nb\n"));
    EXPECT_EQ(resolved(c, Resolution::Theirs), QStringLiteral("theirs\n"));
    EXPECT_TRUE(findConflicts(QStringLiteral("<<<<<<< unfinished\nx\n")).empty());
}

TEST(Outline, HeadingsFiguresLabelsAndSections) {
    const QString text =
        QStringLiteral("= Intro <intro>\nText\n```\n= not a heading\n```\n// = nor this\n== A "
                       "tensor network\n#figure(image(\"w.png\"), caption: [Wires]) <fig:wires>\n");
    const auto entries = outlineOf(QStringLiteral("main.typ"), text);
    ASSERT_EQ(entries.size(), 5U);
    EXPECT_EQ(entries[0].text, QStringLiteral("Intro"));
    EXPECT_EQ(entries[1].kind, OutlineEntry::Kind::Label);
    EXPECT_EQ(entries[2].level, 2);
    EXPECT_EQ(entries[2].line, 7);
    EXPECT_EQ(entries[3].kind, OutlineEntry::Kind::Figure);
    EXPECT_EQ(entries[3].text, QStringLiteral("Wires"));
    EXPECT_EQ(entries[4].text, QStringLiteral("fig:wires"));
    EXPECT_EQ(
        sectionAt(entries, QStringLiteral("main.typ"), text.indexOf(QStringLiteral("#figure"))), 2);
    EXPECT_EQ(sectionAt(entries, QStringLiteral("other.typ"), 0), -1);
}

TEST(Outline, LabelsPassedToFunctionsAreNotEntries) {
    const QString text = QStringLiteral(
        "See #link(<lemma>)[A.1] and #ref(<lemma>), query(heading, <x>), (key: <y>).\n"
        "#strong[Lemma A.1] <lemma>\n$ x $ <eq>\n");
    const auto entries = outlineOf(QStringLiteral("main.typ"), text);
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].text, QStringLiteral("lemma"));
    EXPECT_EQ(entries[0].line, 2);
    EXPECT_EQ(entries[1].text, QStringLiteral("eq"));
}

TEST(Outline, HeadingsWrittenAsCalls) {
    const QString text =
        QStringLiteral("#heading(level: 2, numbering: none)[1.1#h(0.8em)Results] <res>\n"
                       "#heading[Plain]\n#headings(x)[not one]\n// #heading[nor this]\n");
    const auto entries = outlineOf(QStringLiteral("main.typ"), text);
    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].kind, OutlineEntry::Kind::Heading);
    EXPECT_EQ(entries[0].level, 2);
    EXPECT_EQ(entries[0].text, QStringLiteral("1.1 Results"));
    EXPECT_EQ(entries[1].text, QStringLiteral("res"));
    EXPECT_EQ(entries[2].level, 1);
    EXPECT_EQ(entries[2].text, QStringLiteral("Plain"));
}

TEST(Outline, SearchFindsLinesCaseInsensitively) {
    const auto hits =
        search({{QStringLiteral("a.typ"),
                 QStringLiteral("Tensor one tensor\nno\n  a tensor two\n") +
                     QStringLiteral("a long line before the word we look for: tensor")}},
               QStringLiteral("TENSOR"));
    ASSERT_EQ(hits.size(), 3U); // one per line
    EXPECT_EQ(hits[0].line, 1);
    EXPECT_EQ(hits[1].line, 3);
    EXPECT_EQ(hits[1].preview, QStringLiteral("a tensor two"));
    EXPECT_EQ(hits[1].matchStart, 2);
    EXPECT_TRUE(hits[2].preview.startsWith(QStringLiteral("…")));
    EXPECT_EQ(hits[2].preview.mid(hits[2].matchStart, 6), QStringLiteral("tensor"));
    EXPECT_TRUE(search({}, QStringLiteral("  ")).empty());
}

TEST(Outline, SearchListsTheCurrentFileFirst) {
    const std::map<QString, QString> texts{{QStringLiteral("a.typ"), QStringLiteral("x\nx")},
                                           {QStringLiteral("b.typ"), QStringLiteral("x")},
                                           {QStringLiteral("c.typ"), QStringLiteral("x")}};
    const auto hits = search(texts, QStringLiteral("x"), 200, QStringLiteral("c.typ"));
    ASSERT_EQ(hits.size(), 4U);
    EXPECT_EQ(hits[0].path, QStringLiteral("c.typ"));
    EXPECT_EQ(hits[1].path, QStringLiteral("a.typ"));
    EXPECT_EQ(hits[3].path, QStringLiteral("b.typ"));
    // The limit keeps the current file's matches.
    const auto two = search(texts, QStringLiteral("x"), 1, QStringLiteral("b.typ"));
    ASSERT_EQ(two.size(), 1U);
    EXPECT_EQ(two[0].path, QStringLiteral("b.typ"));
    // Without a current file (or one that is not there): by path.
    EXPECT_EQ(search(texts, QStringLiteral("x"), 200, QStringLiteral("none.typ"))[0].path,
              QStringLiteral("a.typ"));
}
