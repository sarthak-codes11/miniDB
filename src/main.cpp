#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

#include "minidb/storage/disk_manager.h"

int main(int argc, char** argv) {
    if (argc != 2 || (std::string(argv[1]) != "write" && std::string(argv[1]) != "read")) {
        std::cerr << "usage: minidb write|read\n";
        return 2;
    }
    try {
        std::filesystem::create_directories("data");
        minidb::DiskManager dm("data/test.db");
        minidb::Page page;

        if (std::string(argv[1]) == "write") {
            const minidb::page_id_t id = dm.get_num_pages() == 1 ? dm.allocate_page() : 1;
            page.payload()[0] = std::byte{42};
            dm.write_page(id, page);
            dm.sync();
            std::cout << "wrote 42 to page " << id << '\n';
            return 0;
        }

        if (dm.get_num_pages() < 2) {
            std::cerr << "no user pages; run 'write' first\n";
            return 1;
        }
        dm.read_page(1, page);
        const int value = std::to_integer<int>(page.payload()[0]);
        std::cout << "read " << value << " from page 1\n";
        return value == 42 ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}