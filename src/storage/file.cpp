#include "minidb/storage/file.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace minidb {

namespace {

#ifdef _WIN32
[[noreturn]] void fail(const std::string& what, DWORD code = GetLastError()) {
    throw std::runtime_error(what + " (Win32 error " + std::to_string(code) + ")");
}
HANDLE as_handle(std::intptr_t h) { return reinterpret_cast<HANDLE>(h); }
#else
[[noreturn]] void fail(const std::string& what, int code = errno) {
    throw std::system_error(code, std::generic_category(), what);
}
#endif

}  // namespace

File::~File() { close(); }

File::File(File&& other) noexcept : handle_(std::exchange(other.handle_, -1)) {}

File& File::operator=(File&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, -1);
    }
    return *this;
}

void File::close() noexcept {
    if (handle_ == -1) return;
#ifdef _WIN32
    CloseHandle(as_handle(handle_));
#else
    ::close(static_cast<int>(handle_));  // also releases the flock
#endif
    handle_ = -1;
}

File File::open(const std::filesystem::path& path) {
#ifdef _WIN32
    // share mode 0 = exclusive: any second open of this file fails.
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) fail("cannot open " + path.string());
    return File(reinterpret_cast<std::intptr_t>(h));
#else
    int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) fail("cannot open " + path.string());
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const int e = errno;
        ::close(fd);
        fail("database file is locked: " + path.string(), e);
    }
    return File(static_cast<std::intptr_t>(fd));
#endif
}

void File::read_exact(std::uint64_t offset, void* buf, std::size_t n) const {
    auto* p = static_cast<char*>(buf);
    while (n > 0) {
#ifdef _WIN32
        OVERLAPPED ov{};
        ov.Offset = static_cast<DWORD>(offset & 0xFFFFFFFFu);
        ov.OffsetHigh = static_cast<DWORD>(offset >> 32);
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(n, 1u << 30));
        DWORD got = 0;
        if (!ReadFile(as_handle(handle_), p, chunk, &got, &ov)) {
            const DWORD e = GetLastError();
            if (e == ERROR_HANDLE_EOF) throw std::runtime_error("unexpected end of file");
            fail("read failed", e);
        }
        if (got == 0) throw std::runtime_error("unexpected end of file");
#else
        const ssize_t got = ::pread(static_cast<int>(handle_), p, n, static_cast<off_t>(offset));
        if (got < 0) {
            if (errno == EINTR) continue;
            fail("read failed");
        }
        if (got == 0) throw std::runtime_error("unexpected end of file");
#endif
        p += got;
        n -= static_cast<std::size_t>(got);
        offset += static_cast<std::uint64_t>(got);
    }
}

void File::write_all(std::uint64_t offset, const void* buf, std::size_t n) {
    const auto* p = static_cast<const char*>(buf);
    while (n > 0) {
#ifdef _WIN32
        OVERLAPPED ov{};
        ov.Offset = static_cast<DWORD>(offset & 0xFFFFFFFFu);
        ov.OffsetHigh = static_cast<DWORD>(offset >> 32);
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(n, 1u << 30));
        DWORD put = 0;
        if (!WriteFile(as_handle(handle_), p, chunk, &put, &ov)) fail("write failed");
#else
        const ssize_t put = ::pwrite(static_cast<int>(handle_), p, n, static_cast<off_t>(offset));
        if (put < 0) {
            if (errno == EINTR) continue;
            fail("write failed");
        }
#endif
        p += put;
        n -= static_cast<std::size_t>(put);
        offset += static_cast<std::uint64_t>(put);
    }
}

void File::sync() {
#ifdef _WIN32
    if (!FlushFileBuffers(as_handle(handle_))) fail("sync failed");
#else
    if (::fsync(static_cast<int>(handle_)) != 0) fail("sync failed");
#endif
}

std::uint64_t File::size() const {
#ifdef _WIN32
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(as_handle(handle_), &sz)) fail("cannot get file size");
    return static_cast<std::uint64_t>(sz.QuadPart);
#else
    struct stat st;
    if (::fstat(static_cast<int>(handle_), &st) != 0) fail("cannot get file size");
    return static_cast<std::uint64_t>(st.st_size);
#endif
}

}  // namespace minidb