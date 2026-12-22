#include "minidb/storage/disk_manager.h"

#include <array>
#include <cstring>
#include <string>

namespace fs = std::filesystem;

namespace minidb {

namespace {

constexpr std::array<std::byte, 8> kMagic = {std::byte{'M'}, std::byte{'I'}, std::byte{'N'},
                                             std::byte{'I'}, std::byte{'D'}, std::byte{'B'},
                                             std::byte{0},   std::byte{1}};
constexpr std::uint32_t kFormatVersion = 1;

// File header layout, relative to the page-0 payload.
constexpr std::size_t kOffMagic = 0;      // 8 bytes
constexpr std::size_t kOffVersion = 8;    // u32
constexpr std::size_t kOffPageSize = 12;  // u32
constexpr std::size_t kOffNumPages = 16;  // u32
constexpr std::size_t kOffFreeHead = 20;  // u32

// Free page layout, relative to its payload.
constexpr std::size_t kOffNext = 0;  // u32: next free page, or kNullPageId

std::uint64_t offset_of(page_id_t id) { return static_cast<std::uint64_t>(id) * kPageSize; }

}  // namespace

DiskManager::DiskManager(const fs::path& path) : path_(path), file_(File::open(path)) {
    const std::uint64_t size = file_.size();
    if (size == 0) {
        init_new_file();
        return;
    }
    if (size % kPageSize != 0) {
        throw std::runtime_error("corrupt database file (size not a multiple of page size): " +
                                 path_.string());
    }
    num_pages_ = static_cast<page_id_t>(size / kPageSize);  // provisional; verified in load_header
    load_header();
}

void DiskManager::init_new_file() {
    num_pages_ = 1;
    free_list_head_ = kNullPageId;
    write_header();
    file_.sync();
}

void DiskManager::write_header() {
    Page page;
    std::byte* h = page.payload();
    std::memcpy(h + kOffMagic, kMagic.data(), kMagic.size());
    store<std::uint32_t>(h + kOffVersion, kFormatVersion);
    store<std::uint32_t>(h + kOffPageSize, static_cast<std::uint32_t>(kPageSize));
    store<std::uint32_t>(h + kOffNumPages, num_pages_);
    store<std::uint32_t>(h + kOffFreeHead, free_list_head_);
    write_raw(kHeaderPageId, page);
}

void DiskManager::load_header() {
    Page page;
    read_raw(kHeaderPageId, page);  // verifies checksum and page id
    const std::byte* h = page.payload();

    if (std::memcmp(h + kOffMagic, kMagic.data(), kMagic.size()) != 0) {
        throw std::runtime_error("not a MiniDB file: " + path_.string());
    }
    const auto version = load<std::uint32_t>(h + kOffVersion);
    if (version != kFormatVersion) {
        throw std::runtime_error("unsupported format version " + std::to_string(version));
    }
    const auto page_size = load<std::uint32_t>(h + kOffPageSize);
    if (page_size != kPageSize) {
        throw std::runtime_error("unsupported page size " + std::to_string(page_size));
    }
    const auto pages = load<std::uint32_t>(h + kOffNumPages);
    if (pages != num_pages_) {
        throw std::runtime_error("corrupt database file: header says " + std::to_string(pages) +
                                 " pages, file has " + std::to_string(num_pages_));
    }
    const auto head = load<std::uint32_t>(h + kOffFreeHead);
    if (head >= num_pages_) {
        throw std::runtime_error("corrupt database file: bad free-list head");
    }
    free_list_head_ = head;
}

void DiskManager::check_user_page(page_id_t id, const char* op) const {
    if (id == kHeaderPageId || id >= num_pages_) {
        throw std::out_of_range(std::string(op) + ": page " + std::to_string(id) +
                                " is not a valid user page");
    }
}

void DiskManager::read_raw(page_id_t id, Page& out) const {
    file_.read_exact(offset_of(id), out.data(), kPageSize);
    if (!out.verify_checksum()) {
        throw ChecksumError("checksum mismatch on page " + std::to_string(id));
    }
    if (out.page_id() != id) {
        throw ChecksumError("page " + std::to_string(id) + " contains page id " +
                            std::to_string(out.page_id()) + " (misdirected write?)");
    }
}

void DiskManager::write_raw(page_id_t id, Page& page) {
    page.set_page_id(id);
    page.update_checksum();
    file_.write_all(offset_of(id), page.data(), kPageSize);
}

void DiskManager::read_page(page_id_t id, Page& out) const {
    check_user_page(id, "read_page");
    read_raw(id, out);
}

void DiskManager::write_page(page_id_t id, Page& page) {
    check_user_page(id, "write_page");
    write_raw(id, page);
}

page_id_t DiskManager::allocate_page() {
    Page page;

    if (free_list_head_ != kNullPageId) {
        const page_id_t id = free_list_head_;
        read_raw(id, page);
        const auto next = load<std::uint32_t>(page.payload() + kOffNext);
        if (next >= num_pages_) {
            throw std::runtime_error("corrupt free list at page " + std::to_string(id));
        }
        page.reset();
        write_raw(id, page);  // hand out a zeroed page

        const page_id_t old_head = free_list_head_;
        free_list_head_ = next;
        try {
            write_header();
        } catch (...) {
            free_list_head_ = old_head;
            throw;
        }
        return id;
    }

    const page_id_t id = num_pages_;
    write_raw(id, page);  // writing at the end extends the file
    ++num_pages_;
    try {
        write_header();
    } catch (...) {
        --num_pages_;
        throw;
    }
    return id;
}

void DiskManager::deallocate_page(page_id_t id) {
    check_user_page(id, "deallocate_page");
    Page page;
    store<std::uint32_t>(page.payload() + kOffNext, free_list_head_);
    write_raw(id, page);

    const page_id_t old_head = free_list_head_;
    free_list_head_ = id;
    try {
        write_header();
    } catch (...) {
        free_list_head_ = old_head;
        throw;
    }
}

}  // namespace minidb