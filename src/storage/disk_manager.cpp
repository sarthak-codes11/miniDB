#include "minidb/storage/disk_manager.h"

#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace minidb {

namespace {
std::streamoff offset_of(page_id_t id) {
    return static_cast<std::streamoff>(id) * static_cast<std::streamoff>(kPageSize);
}
}  // namespace

DiskManager::DiskManager(const fs::path& path) : path_(path) {
    if (!fs::exists(path_)) {
        std::ofstream create(path_, std::ios::binary);
        if (!create) {
            throw std::runtime_error("cannot create database file: " + path_.string());
        }
    }

    const auto size = fs::file_size(path_);
    if (size % kPageSize != 0) {
        throw std::runtime_error("corrupt database file (size not a multiple of page size): " +
                                 path_.string());
    }

    file_.open(path_, std::ios::in | std::ios::out | std::ios::binary);
    if (!file_) {
        throw std::runtime_error("cannot open database file: " + path_.string());
    }
    num_pages_ = static_cast<page_id_t>(size / kPageSize);
}

void DiskManager::read_page(page_id_t id, Page& out) {
    if (id >= num_pages_) {
        throw std::out_of_range("read_page: page " + std::to_string(id) + " does not exist");
    }
    file_.clear();
    file_.seekg(offset_of(id));
    // reinterpret_cast: iostreams take char*, our page holds std::byte.
    file_.read(reinterpret_cast<char*>(out.data()), kPageSize);
    if (!file_) {
        throw std::runtime_error("read_page: I/O error on page " + std::to_string(id));
    }
}

void DiskManager::write_page(page_id_t id, const Page& page) {
    if (id > num_pages_) {
        throw std::out_of_range("write_page: page " + std::to_string(id) +
                                " would leave a gap in the file");
    }
    file_.clear();
    file_.seekp(offset_of(id));
    file_.write(reinterpret_cast<const char*>(page.data()), kPageSize);
    file_.flush();
    if (!file_) {
        throw std::runtime_error("write_page: I/O error on page " + std::to_string(id));
    }
    if (id == num_pages_) {
        ++num_pages_;
    }
}

}  // namespace minidb