#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace minidb {

// Thin RAII wrapper over the OS file API (Win32 / POSIX).
// Positional I/O: every call takes an explicit offset, so there is no shared file cursor.
// The file is opened with an exclusive lock, so a second process or handle is rejected.
class File {
public:
    File() = default;
    ~File();
    File(File&& other) noexcept;
    File& operator=(File&& other) noexcept;
    File(const File&) = delete;
    File& operator=(const File&) = delete;

    // Opens read/write, creating the file if missing. Throws on error or if already locked.
    static File open(const std::filesystem::path& path);

    // Reads exactly n bytes at offset. Throws on I/O error or end-of-file.
    void read_exact(std::uint64_t offset, void* buf, std::size_t n) const;

    // Writes exactly n bytes at offset (extends the file if needed). Data reaches the OS only.
    void write_all(std::uint64_t offset, const void* buf, std::size_t n);

    // Forces written data to the physical device (fsync / FlushFileBuffers).
    void sync();

    std::uint64_t size() const;

private:
    explicit File(std::intptr_t handle) : handle_(handle) {}
    void close() noexcept;

    std::intptr_t handle_ = -1;  // HANDLE on Windows, fd on POSIX; -1 means closed
};

}  // namespace minidb