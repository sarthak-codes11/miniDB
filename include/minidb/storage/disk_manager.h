#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>

#include "minidb/storage/page.h"

namespace minidb {

using page_id_t = std::uint32_t;

class DiskManager {
public:
    // Opens the file, creating it if missing. Throws on I/O error or a corrupt size.
    explicit DiskManager(const std::filesystem::path& path);

    // Throws std::out_of_range if id >= get_num_pages().
    void read_page(page_id_t id, Page& out);

    // Allowed for id <= get_num_pages(); id == get_num_pages() appends.
    void write_page(page_id_t id, const Page& page);

    page_id_t get_num_pages() const { return num_pages_; }

private:
    std::filesystem::path path_;
    std::fstream file_;  // closed automatically (RAII)
    page_id_t num_pages_ = 0;
};

}  // namespace minidb