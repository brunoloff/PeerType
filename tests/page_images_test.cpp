#include "ui/page_images.hpp"

#include <gtest/gtest.h>

using peertype::ui::PageSource;

TEST(PageSource, KnowsWhichPagesAreOnScreen) {
    PageSource source;
    source.setVisible(2, 4);
    EXPECT_FALSE(source.isVisible(1));
    EXPECT_TRUE(source.isVisible(2));
    EXPECT_TRUE(source.isVisible(4));
    EXPECT_FALSE(source.isVisible(5));
}

TEST(PageSource, TakesTheRangeEitherWayRound) {
    PageSource source;
    EXPECT_TRUE(source.isVisible(0)); // before the preview says, the first page
    EXPECT_FALSE(source.isVisible(1));
    source.setVisible(7, 3);
    EXPECT_TRUE(source.isVisible(3));
    EXPECT_TRUE(source.isVisible(7));
    EXPECT_FALSE(source.isVisible(8));
}
