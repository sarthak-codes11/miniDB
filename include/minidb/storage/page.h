#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "minidb/common/bytes.h"

namespace minidb {

inline constexpr std::size_t kPageSize = 4096;
inline constexpr std::size_t kPageHeaderSize = 16;
inline constexpr std::size_t kPagePayloadSize = kPageSize - kPageHeaderSize;

// Page layout (little-endian):
//   [0..4)   checksum  CRC32C of bytes [4..4096)
//   [4..8)   page_id   catches misdirected writes
//   [8..16)  lsn       reserved for the WAL
//   [16..)   payload
class Page {
public:
    std::byte* data() { return data_.data(); }
    const std::byte* data() const { return data_.data(); }

    std::byte* payload() { return data_.data() + kPageHeaderSize; }
    const std::byte* payload() const { return data_.data() + kPageHeaderSize; }

    std::uint32_t checksum() const { return load<std::uint32_t>(data_.data() + kChecksumOffset); }
    std::uint32_t page_id() const { return load<std::uint32_t>(data_.data() + kPageIdOffset); }
    std::uint64_t lsn() const { return load<std::uint64_t>(data_.data() + kLsnOffset); }

    void set_page_id(std::uint32_t id) { store(data_.data() + kPageIdOffset, id); }
    void set_lsn(std::uint64_t lsn) { store(data_.data() + kLsnOffset, lsn); }

    // Recomputes and stores the checksum. Call after the last modification, before writing.
    void update_checksum();
    // True if the stored checksum matches the page contents.
    bool verify_checksum() const;

    void reset() { data_.fill(std::byte{0}); }

private:
    static constexpr std::size_t kChecksumOffset = 0;
    static constexpr std::size_t kPageIdOffset = 4;
    static constexpr std::size_t kLsnOffset = 8;

    std::uint32_t compute_checksum() const;

    std::array<std::byte, kPageSize> data_{};
};

}  // namespace minidb