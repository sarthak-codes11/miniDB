#include "minidb/storage/disk_manager.h"

#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace minidb {

namespace {
std::uint64_t offset_of(page_id_t id) { return static_cast<std::uint64_t>(id) * kPageSize; }
}  // namespace

DiskManager::DiskManager(const fs::path& path) : path_(path), file_(File::open(path)) {
    const std::uint64_t size = file_.size();
    if (size % kPageSize != 0) {
        throw std::runtime_error("corrupt database file (size not a multiple of page size): " +
                                 path_.string());
    }
    num_pages_ = static_cast<page_id_t>(size / kPageSize);
}

void DiskManager::read_page(page_id_t id, Page& out) const {
    if (id >= num_pages_) {
        throw std::out_of_range("read_page: page " + std::to_string(id) + " does not exist");
    }
    file_.read_exact(offset_of(id), out.data(), kPageSize);
}

void DiskManager::write_page(page_id_t id, const Page& page) {
    if (id > num_pages_) {
        throw std::out_of_range("write_page: page " + std::to_string(id) +
                                " would leave a gap in the file");
    }
    file_.write_all(offset_of(id), page.data(), kPageSize);
    if (id == num_pages_) {
        ++num_pages_;
    }
}

}  // namespace minidb