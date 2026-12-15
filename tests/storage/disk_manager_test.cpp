#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "minidb/storage/disk_manager.h"

namespace fs = std::filesystem;
using minidb::DiskManager;
using minidb::kPageSize;
using minidb::Page;

class DiskManagerTest : public ::testing::Test {
protected:
    fs::path path_;

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = fs::temp_directory_path() / (std::string("minidb_") + info->name() + ".db");
        fs::remove(path_);
    }
    void TearDown() override { fs::remove(path_); }
};

TEST_F(DiskManagerTest, NewFileHasZeroPages) {
    DiskManager dm(path_);
    EXPECT_EQ(dm.get_num_pages(), 0u);
}

TEST_F(DiskManagerTest, WriteThenReadSameSession) {
    DiskManager dm(path_);
    Page in;
    in.data()[0] = std::byte{42};
    in.data()[kPageSize - 1] = std::byte{9};
    dm.write_page(0, in);
    EXPECT_EQ(dm.get_num_pages(), 1u);

    Page out;
    dm.read_page(0, out);
    EXPECT_EQ(out.data()[0], std::byte{42});
    EXPECT_EQ(out.data()[kPageSize - 1], std::byte{9});
}

TEST_F(DiskManagerTest, PersistsAcrossReopen) {
    {
        DiskManager dm(path_);
        Page p;
        p.data()[0] = std::byte{42};
        dm.write_page(0, p);
    }  // dm destroyed here: file closed
    {
        DiskManager dm(path_);
        EXPECT_EQ(dm.get_num_pages(), 1u);
        Page p;
        dm.read_page(0, p);
        EXPECT_EQ(p.data()[0], std::byte{42});
    }
}

TEST_F(DiskManagerTest, FileContainsExactlyTheExpectedBytes) {
    {
        DiskManager dm(path_);
        Page p;
        p.data()[0] = std::byte{42};
        p.data()[100] = std::byte{7};
        dm.write_page(0, p);
    }
    std::ifstream f(path_, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    ASSERT_EQ(bytes.size(), kPageSize);
    EXPECT_EQ(bytes[0], 42);
    EXPECT_EQ(bytes[100], 7);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0 && i != 100){ 
            ASSERT_EQ(bytes[i], 0) << "unexpected nonzero byte at " << i;
        }
    }

}

TEST_F(DiskManagerTest, MultiplePagesKeepTheirOwnData) {
    DiskManager dm(path_);
    for (int i = 0; i < 3; ++i) {
        Page p;
        p.data()[0] = static_cast<std::byte>(10 + i);
        dm.write_page(static_cast<minidb::page_id_t>(i), p);
    }
    EXPECT_EQ(dm.get_num_pages(), 3u);
    for (int i = 0; i < 3; ++i) {
        Page p;
        dm.read_page(static_cast<minidb::page_id_t>(i), p);
        EXPECT_EQ(p.data()[0], static_cast<std::byte>(10 + i));
    }
}

TEST_F(DiskManagerTest, OverwriteDoesNotGrowFile) {
    DiskManager dm(path_);
    Page p;
    dm.write_page(0, p);
    p.data()[0] = std::byte{5};
    dm.write_page(0, p);
    EXPECT_EQ(dm.get_num_pages(), 1u);
    Page out;
    dm.read_page(0, out);
    EXPECT_EQ(out.data()[0], std::byte{5});
}

TEST_F(DiskManagerTest, ReadMissingPageThrows) {
    DiskManager dm(path_);
    Page p;
    EXPECT_THROW(dm.read_page(0, p), std::out_of_range);
}

TEST_F(DiskManagerTest, WriteWithGapThrows) {
    DiskManager dm(path_);
    Page p;
    EXPECT_THROW(dm.write_page(5, p), std::out_of_range);
    EXPECT_EQ(dm.get_num_pages(), 0u);
}

TEST_F(DiskManagerTest, CorruptFileSizeThrows) {
    {
        std::ofstream f(path_, std::ios::binary);
        f << "not a multiple of 4096 bytes";
    }
    EXPECT_THROW(DiskManager dm(path_), std::runtime_error);
}