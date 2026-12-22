#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>

#include "minidb/storage/file.h"
#include "minidb/storage/page.h"

namespace minidb {

using page_id_t = std::uint32_t;

inline constexpr page_id_t kHeaderPageId = 0;  // file header, managed internally
inline constexpr page_id_t kNullPageId = 0;    // never a user page, so usable as "none"

// Thrown when a page fails its checksum or carries the wrong page id.
class ChecksumError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Page 0 holds the file header; user pages are 1..num_pages-1.
class DiskManager {
public:
    // Opens or creates the file (exclusive lock). A new file gets a header page.
    // Throws on I/O error, bad magic/version, corrupt header, or ChecksumError.
    explicit DiskManager(const std::filesystem::path& path);

    // Returns a zeroed page: reuses a freed page if any, otherwise extends the file.
    page_id_t allocate_page();

    // Puts the page on the free list. Does not detect double frees yet.
    void deallocate_page(page_id_t id);

    // Throws std::out_of_range for the header page or ids >= get_num_pages(),
    // ChecksumError if the page is corrupt.
    void read_page(page_id_t id, Page& out) const;

    // Stamps page_id and checksum into `page`, then writes it. The page must be allocated.
    // Data reaches the OS only; call sync() for durability.
    void write_page(page_id_t id, Page& page);

    void sync() { file_.sync(); }

    // Total pages in the file, including the header page.
    page_id_t get_num_pages() const { return num_pages_; }

private:
    void init_new_file();
    void load_header();
    void write_header();
    void check_user_page(page_id_t id, const char* op) const;
    void read_raw(page_id_t id, Page& out) const;
    void write_raw(page_id_t id, Page& page);

    std::filesystem::path path_;
    File file_;
    page_id_t num_pages_ = 0;
    page_id_t free_list_head_ = kNullPageId;
};

}  // namespace minidb