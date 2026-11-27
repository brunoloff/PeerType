#include "typst/inspect.hpp"

#include <gtest/gtest.h>

using namespace peertype::typst;

namespace {

int at(const QVariantMap &range, const char *end) {
    return range.value(QString::fromLatin1(end)).toMap().value(QStringLiteral("start")).toInt();
}

} // namespace

TEST(Inspect, GivesTheCallsAroundAPositionInUtf16) {
    const QString text = QStringLiteral("é #block(width: 50%)[in #v(1em)] x");
    const QVariantMap found = inspectAt(text, text.indexOf(QStringLiteral("1em")));
    const QVariantList calls = found.value(QStringLiteral("calls")).toList();
    ASSERT_EQ(calls.size(), 2);
    const QVariantMap block = calls[1].toMap();
    EXPECT_EQ(block.value(QStringLiteral("name")).toString(), QStringLiteral("block"));
    EXPECT_EQ(at(block, "range"), 2);
    const QVariantMap width = block.value(QStringLiteral("items")).toList()[0].toMap();
    EXPECT_EQ(at(width, "value"), text.indexOf(QStringLiteral("50%")));
    EXPECT_FALSE(block.value(QStringLiteral("params")).toList().isEmpty());
    EXPECT_EQ(found.value(QStringLiteral("mode")).toString(), QStringLiteral("code"));
    EXPECT_TRUE(inspectAt(text, 999).isEmpty());
    EXPECT_TRUE(inspectAt(text, -1).isEmpty());
}

TEST(Inspect, ListsSpacersAndSetRules) {
    const QString text = QStringLiteral("#set text(size: 9pt)\nA\n#pagebreak()\nB #h(1cm) C");
    const QVariantList spacers = spacersOf(text);
    ASSERT_EQ(spacers.size(), 2);
    EXPECT_EQ(spacers[0].toMap().value(QStringLiteral("name")).toString(),
              QStringLiteral("pagebreak"));
    const QVariantList rules = setRulesOf(text);
    ASSERT_EQ(rules.size(), 1);
    EXPECT_TRUE(rules[0].toMap().value(QStringLiteral("set")).toBool());
    EXPECT_TRUE(setRulesOf(QString()).isEmpty());
}

// The link card's lookup in the editor's text as it is (LK-01, LK-02): UTF-16 positions.
TEST(Inspect, FindsTheLinkAroundAPositionInUtf16) {
    const QString text = QStringLiteral("é #link(\"https://a.org\")[the site] and https://b.org x");
    const QVariantMap call = linkIn(text, text.indexOf(QStringLiteral("site")));
    const auto value = [&call](const char *key) {
        return call.value(QString::fromLatin1(key)).toInt();
    };
    EXPECT_EQ(value("start"), 2);
    EXPECT_EQ(text.mid(value("targetStart"), value("targetEnd") - value("targetStart")),
              QStringLiteral("\"https://a.org\""));
    EXPECT_EQ(text.mid(value("bodyStart"), value("bodyEnd") - value("bodyStart")),
              QStringLiteral("the site"));
    EXPECT_TRUE(call.value(QStringLiteral("hasBody")).toBool());
    const QVariantMap bare = linkIn(text, text.indexOf(QStringLiteral("b.org")));
    EXPECT_FALSE(bare.value(QStringLiteral("hasBody")).toBool());
    EXPECT_EQ(bare.value(QStringLiteral("targetStart")).toInt(),
              text.indexOf(QStringLiteral("https://b.org")));
}

TEST(Inspect, FindsNoLinkOutsideLinks) {
    const QString text = QStringLiteral("Plain #link(\"x\")[y] text");
    EXPECT_TRUE(linkIn(text, 2).isEmpty());
    EXPECT_TRUE(linkIn(text, text.size()).isEmpty());
    EXPECT_TRUE(linkIn(text, 999).isEmpty());
    EXPECT_TRUE(linkIn(text, -1).isEmpty());
    EXPECT_TRUE(linkIn(QString(), 0).isEmpty());
}
