#include "minidb/storage/page.h"

#include "minidb/common/crc32c.h"

namespace minidb {

std::uint32_t Page::compute_checksum() const {
    // Skip the checksum field itself.
    return crc32c(data_.data() + kPageIdOffset, kPageSize - kPageIdOffset);
}

void Page::update_checksum() { store(data_.data() + kChecksumOffset, compute_checksum()); }

bool Page::verify_checksum() const { return checksum() == compute_checksum(); }

}  // namespace minidb