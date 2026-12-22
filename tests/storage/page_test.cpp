#include <gtest/gtest.h>

#include <algorithm>

#include "minidb/storage/page.h"

using minidb::kPageHeaderSize;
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

TEST(PageTest, PayloadStartsAfterHeader) {
    Page page;
    EXPECT_EQ(page.payload(), page.data() + kPageHeaderSize);
}

TEST(PageTest, HeaderFieldsRoundTripLittleEndian) {
    Page page;
    page.set_page_id(1);
    page.set_lsn(0x1122334455667788ull);
    EXPECT_EQ(page.page_id(), 1u);
    EXPECT_EQ(page.lsn(), 0x1122334455667788ull);
    EXPECT_EQ(page.data()[4], std::byte{1});
    EXPECT_EQ(page.data()[5], std::byte{0});
    EXPECT_EQ(page.data()[8], std::byte{0x88});
    EXPECT_EQ(page.data()[15], std::byte{0x11});
}

TEST(PageTest, ChecksumDetectsModification) {
    Page page;
    page.payload()[10] = std::byte{5};
    page.update_checksum();
    EXPECT_TRUE(page.verify_checksum());

    page.payload()[10] = std::byte{6};
    EXPECT_FALSE(page.verify_checksum());
}

TEST(PageTest, ChecksumCoversHeaderFields) {
    Page page;
    page.update_checksum();
    page.set_page_id(9);
    EXPECT_FALSE(page.verify_checksum());
}