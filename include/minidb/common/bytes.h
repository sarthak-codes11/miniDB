#pragma once

#include <bit>
#include <cstddef>
#include <cstring>
#include <type_traits>

// On-disk integers are little-endian. We memcpy host values directly,
// so refuse to compile on a big-endian host instead of writing wrong files.
static_assert(std::endian::native == std::endian::little,
              "MiniDB on-disk format assumes a little-endian host");

namespace minidb {

template <typename T>
T load(const std::byte* p) {
    static_assert(std::is_trivially_copyable_v<T>);
    T v;
    std::memcpy(&v, p, sizeof(T));
    return v;
}

template <typename T>
void store(std::byte* p, T v) {
    static_assert(std::is_trivially_copyable_v<T>);
    std::memcpy(p, &v, sizeof(T));
}

}  // namespace minidb