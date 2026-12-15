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
            page.data()[0] = std::byte{42};
            dm.write_page(0, page);
            std::cout << "wrote 42 to page 0\n";
            return 0;
        }

        if (dm.get_num_pages() == 0) {
            std::cerr << "no pages in database; run 'write' first\n";
            return 1;
        }
        dm.read_page(0, page);
        const int value = std::to_integer<int>(page.data()[0]);
        std::cout << "read " << value << " from page 0\n";
        return value == 42 ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}