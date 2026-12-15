#include <gtest/gtest.h>

#include <algorithm>

#include "minidb/storage/page.h"

using minidb::kPageSize;
using minidb::Page;

static bool isZeroed(const Page& page) {
    return std::all_of(page.data(), page.data() + kPageSize,
                       [](std::byte b) { return b == std::byte{0}; });
}

TEST(PageTest, StartsZeroed) {
    Page page;
    EXPECT_TRUE(isZeroed(page));
}

TEST(PageTest, StoresAndResets) {
    Page page;
    page.data()[0] = std::byte{42};
    page.data()[kPageSize - 1] = std::byte{7};
    EXPECT_EQ(page.data()[0], std::byte{42});
    EXPECT_EQ(page.data()[kPageSize - 1], std::byte{7});

    page.reset();
    EXPECT_TRUE(isZeroed(page));
}