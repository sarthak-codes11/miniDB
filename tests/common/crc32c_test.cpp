#include <gtest/gtest.h>

#include "minidb/common/crc32c.h"

using minidb::crc32c;

TEST(Crc32cTest, KnownVector) {
    const char s[] = "123456789";
    EXPECT_EQ(crc32c(s, 9), 0xE3069283u);
}

TEST(Crc32cTest, EmptyInputIsZero) { EXPECT_EQ(crc32c(nullptr, 0), 0u); }

TEST(Crc32cTest, DetectsSingleBitFlip) {
    char a[] = "hello world";
    const auto before = crc32c(a, sizeof(a));
    a[3] ^= 0x01;
    EXPECT_NE(crc32c(a, sizeof(a)), before);
}