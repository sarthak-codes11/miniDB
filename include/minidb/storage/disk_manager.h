#pragma once

#include <cstdint>
#include <filesystem>

#include "minidb/storage/file.h"
#include "minidb/storage/page.h"

namespace minidb {

using page_id_t = std::uint32_t;

class DiskManager {
public:
    // Opens (or creates) the file with an exclusive lock.
    // Throws on I/O error, if locked, or if the size is not a multiple of the page size.
    explicit DiskManager(const std::filesystem::path& path);

    // Throws std::out_of_range if id >= get_num_pages().
    void read_page(page_id_t id, Page& out) const;

    // Allowed for id <= get_num_pages(); id == get_num_pages() appends.
    // Data reaches the OS only. Call sync() for durability.
    void write_page(page_id_t id, const Page& page);

    // Forces all written pages to the physical device.
    void sync() { file_.sync(); }

    page_id_t get_num_pages() const { return num_pages_; }

private:
    std::filesystem::path path_;
    File file_;
    page_id_t num_pages_ = 0;
};

}  // namespace minidb