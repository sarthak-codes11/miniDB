#pragma once

#include <array>
#include <cstddef>

namespace minidb {

inline constexpr std::size_t kPageSize = 4096;

class Page {
public:
    std::byte* data() { return data_.data(); }
    const std::byte* data() const { return data_.data(); }

    void reset() { data_.fill(std::byte{0}); }

private:
    std::array<std::byte, kPageSize> data_{};  // {} zeroes it
};

}  // namespace minidb