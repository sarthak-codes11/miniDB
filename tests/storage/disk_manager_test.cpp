#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "minidb/storage/disk_manager.h"

namespace fs = std::filesystem;
using minidb::ChecksumError;
using minidb::DiskManager;
using minidb::kPageHeaderSize;
using minidb::kPagePayloadSize;
using minidb::kPageSize;
using minidb::Page;
using minidb::page_id_t;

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

static std::vector<char> read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static void write_file(const fs::path& p, const std::vector<char>& bytes) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

static void flip_byte(const fs::path& p, std::size_t offset) {
    auto bytes = read_file(p);
    bytes.at(offset) ^= 0x01;
    write_file(p, bytes);
}

TEST_F(DiskManagerTest, NewFileHasOnlyHeaderPage) {
    {
        DiskManager dm(path_);
        EXPECT_EQ(dm.get_num_pages(), 1u);
    }
    EXPECT_EQ(fs::file_size(path_), kPageSize);
}

TEST_F(DiskManagerTest, AllocateWriteReadSameSession) {
    DiskManager dm(path_);
    const page_id_t id = dm.allocate_page();
    EXPECT_EQ(id, 1u);
    EXPECT_EQ(dm.get_num_pages(), 2u);

    Page in;
    in.payload()[0] = std::byte{42};
    in.payload()[kPagePayloadSize - 1] = std::byte{9};
    dm.write_page(id, in);

    Page out;
    dm.read_page(id, out);
    EXPECT_EQ(out.payload()[0], std::byte{42});
    EXPECT_EQ(out.payload()[kPagePayloadSize - 1], std::byte{9});
    EXPECT_EQ(out.page_id(), id);
}

TEST_F(DiskManagerTest, PersistsAcrossReopen) {
    {
        DiskManager dm(path_);
        const page_id_t id = dm.allocate_page();
        Page p;
        p.payload()[0] = std::byte{42};
        dm.write_page(id, p);
        dm.sync();
    }
    {
        DiskManager dm(path_);
        EXPECT_EQ(dm.get_num_pages(), 2u);
        Page p;
        dm.read_page(1, p);
        EXPECT_EQ(p.payload()[0], std::byte{42});
    }
}

TEST_F(DiskManagerTest, FileContainsExactlyTheExpectedBytes) {
    {
        DiskManager dm(path_);
        const page_id_t id = dm.allocate_page();
        Page p;
        p.payload()[0] = std::byte{42};
        p.payload()[100] = std::byte{7};
        dm.write_page(id, p);
    }
    const auto bytes = read_file(path_);
    ASSERT_EQ(bytes.size(), 2 * kPageSize);

    // Page 0: magic at the start of the payload.
    EXPECT_EQ(std::memcmp(bytes.data() + kPageHeaderSize, "MINIDB\0\1", 8), 0);

    // Page 1: page_id field, payload bytes, everything else zero.
    const std::size_t base = kPageSize;
    EXPECT_EQ(bytes[base + 4], 1);
    EXPECT_EQ(bytes[base + 5], 0);
    EXPECT_EQ(bytes[base + kPageHeaderSize], 42);
    EXPECT_EQ(bytes[base + kPageHeaderSize + 100], 7);
    for (std::size_t i = kPageHeaderSize; i < kPageSize; ++i) {
        if (i != kPageHeaderSize && i != kPageHeaderSize + 100) {
            ASSERT_EQ(bytes[base + i], 0) << "unexpected nonzero byte at " << i;
        }
    }
}

TEST_F(DiskManagerTest, MultiplePagesKeepTheirOwnData) {
    DiskManager dm(path_);
    for (int i = 0; i < 3; ++i) {
        const page_id_t id = dm.allocate_page();
        EXPECT_EQ(id, static_cast<page_id_t>(i + 1));
        Page p;
        p.payload()[0] = static_cast<std::byte>(10 + i);
        dm.write_page(id, p);
    }
    EXPECT_EQ(dm.get_num_pages(), 4u);
    for (int i = 0; i < 3; ++i) {
        Page p;
        dm.read_page(static_cast<page_id_t>(i + 1), p);
        EXPECT_EQ(p.payload()[0], static_cast<std::byte>(10 + i));
    }
}

TEST_F(DiskManagerTest, OverwriteDoesNotGrowFile) {
    DiskManager dm(path_);
    const page_id_t id = dm.allocate_page();
    Page p;
    dm.write_page(id, p);
    p.payload()[0] = std::byte{5};
    dm.write_page(id, p);
    EXPECT_EQ(dm.get_num_pages(), 2u);
    Page out;
    dm.read_page(id, out);
    EXPECT_EQ(out.payload()[0], std::byte{5});
}

TEST_F(DiskManagerTest, ReadInvalidPageThrows) {
    DiskManager dm(path_);
    Page p;
    EXPECT_THROW(dm.read_page(0, p), std::out_of_range);  // header page is internal
    EXPECT_THROW(dm.read_page(1, p), std::out_of_range);  // not allocated
}

TEST_F(DiskManagerTest, WriteInvalidPageThrows) {
    DiskManager dm(path_);
    Page p;
    EXPECT_THROW(dm.write_page(0, p), std::out_of_range);
    EXPECT_THROW(dm.write_page(5, p), std::out_of_range);
    EXPECT_EQ(dm.get_num_pages(), 1u);
}

TEST_F(DiskManagerTest, FlippedByteInPageIsDetected) {
    {
        DiskManager dm(path_);
        const page_id_t id = dm.allocate_page();
        Page p;
        p.payload()[0] = std::byte{42};
        dm.write_page(id, p);
    }
    flip_byte(path_, kPageSize + 500);
    DiskManager dm(path_);
    Page p;
    EXPECT_THROW(dm.read_page(1, p), ChecksumError);
}

TEST_F(DiskManagerTest, FlippedByteInHeaderIsDetectedOnOpen) {
    { DiskManager dm(path_); }
    flip_byte(path_, 100);
    EXPECT_THROW(DiskManager dm(path_), ChecksumError);
}

TEST_F(DiskManagerTest, MisdirectedPageIsDetected) {
    {
        DiskManager dm(path_);
        for (int i = 0; i < 2; ++i) {
            const page_id_t id = dm.allocate_page();
            Page p;
            p.payload()[0] = static_cast<std::byte>(i + 1);
            dm.write_page(id, p);
        }
    }
    // Copy page 1 over page 2: valid checksum, wrong page id.
    auto bytes = read_file(path_);
    std::copy(bytes.begin() + kPageSize, bytes.begin() + 2 * kPageSize,
              bytes.begin() + 2 * kPageSize);
    write_file(path_, bytes);

    DiskManager dm(path_);
    Page p;
    EXPECT_NO_THROW(dm.read_page(1, p));
    EXPECT_THROW(dm.read_page(2, p), ChecksumError);
}

TEST_F(DiskManagerTest, GarbageFileIsRejected) {
    write_file(path_, std::vector<char>(kPageSize, 0));
    EXPECT_THROW(DiskManager dm(path_), std::runtime_error);
}

TEST_F(DiskManagerTest, CorruptFileSizeThrows) {
    write_file(path_, std::vector<char>(100, 'x'));
    EXPECT_THROW(DiskManager dm(path_), std::runtime_error);
}

TEST_F(DiskManagerTest, FreedPagesAreReusedLifo) {
    DiskManager dm(path_);
    EXPECT_EQ(dm.allocate_page(), 1u);
    EXPECT_EQ(dm.allocate_page(), 2u);
    EXPECT_EQ(dm.allocate_page(), 3u);

    dm.deallocate_page(1);
    dm.deallocate_page(3);
    EXPECT_EQ(dm.allocate_page(), 3u);
    EXPECT_EQ(dm.allocate_page(), 1u);
    EXPECT_EQ(dm.allocate_page(), 4u);  // free list empty: file grows
    EXPECT_EQ(dm.get_num_pages(), 5u);
}

TEST_F(DiskManagerTest, ReusedPageIsZeroed) {
    DiskManager dm(path_);
    const page_id_t id = dm.allocate_page();
    Page p;
    p.payload()[0] = std::byte{99};
    dm.write_page(id, p);
    dm.deallocate_page(id);
    EXPECT_EQ(dm.allocate_page(), id);
    Page out;
    dm.read_page(id, out);
    EXPECT_EQ(out.payload()[0], std::byte{0});
}

TEST_F(DiskManagerTest, FreeListPersistsAcrossReopen) {
    {
        DiskManager dm(path_);
        dm.allocate_page();
        dm.allocate_page();
        dm.deallocate_page(1);
    }
    DiskManager dm(path_);
    EXPECT_EQ(dm.allocate_page(), 1u);
    EXPECT_EQ(dm.get_num_pages(), 3u);
}

TEST_F(DiskManagerTest, DeallocateInvalidPageThrows) {
    DiskManager dm(path_);
    EXPECT_THROW(dm.deallocate_page(0), std::out_of_range);
    EXPECT_THROW(dm.deallocate_page(1), std::out_of_range);
}