#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

#include "minidb/storage/file.h"

namespace fs = std::filesystem;
using minidb::File;

class FileTest : public ::testing::Test {
protected:
    fs::path path_;

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = fs::temp_directory_path() / (std::string("minidb_file_") + info->name() + ".bin");
        fs::remove(path_);
    }
    void TearDown() override { fs::remove(path_); }
};

TEST_F(FileTest, WriteReadAtOffset) {
    File f = File::open(path_);
    EXPECT_EQ(f.size(), 0u);
    f.write_all(10, "hello", 5);
    EXPECT_EQ(f.size(), 15u);
    char out[5];
    f.read_exact(10, out, 5);
    EXPECT_EQ(std::string(out, 5), "hello");
}

TEST_F(FileTest, ReadPastEndThrows) {
    File f = File::open(path_);
    char b[4];
    EXPECT_THROW(f.read_exact(0, b, 4), std::runtime_error);
}

TEST_F(FileTest, SecondOpenIsRejected) {
    File a = File::open(path_);
    EXPECT_ANY_THROW(File::open(path_));
}

TEST_F(FileTest, ReopenAfterCloseWorks) {
    {
        File a = File::open(path_);
        a.write_all(0, "x", 1);
        a.sync();
    }
    File b = File::open(path_);
    EXPECT_EQ(b.size(), 1u);
}

TEST_F(FileTest, MoveTransfersOwnership) {
    File a = File::open(path_);
    File b = std::move(a);
    b.write_all(0, "x", 1);
    EXPECT_EQ(b.size(), 1u);
}