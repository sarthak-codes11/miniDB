#pragma once

#include <cstddef>
#include <cstdint>

namespace minidb {

// CRC-32C (Castagnoli), table-driven. crc32c("123456789") == 0xE3069283.
std::uint32_t crc32c(const void* data, std::size_t n);

}  // namespace minidb