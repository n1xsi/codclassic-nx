#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace rex::graphics::vulkan {

// CPU snapshots of the last bytes staged for Vulkan. Only the command processor accesses them.
class SharedMemoryUploadCache {
 public:
  static constexpr uint32_t kPageSize = 4096;

  // Both the guest address and the staging allocation are in whole pages.
  bool Stage(uint32_t address, const uint8_t* guest, size_t size, uint8_t* staging) {
    const uint32_t first = address / kPageSize;
    const uint32_t count = uint32_t(size / kPageSize);
    if (Matches(first, count, guest)) {
      return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t page = first + i;
      uint16_t& slot = lookup_[page % lookup_.size()];
      if (tags_[slot] != page + 1) {
        slot = next_slot_;
        next_slot_ = (next_slot_ + 1) % kSlotCount;
        tags_[slot] = page + 1;
      }
      // Stage from the snapshot so it describes exactly what the GPU receives,
      // even if another thread is already writing the next frame's data.
      std::memcpy(bytes_[slot].data(), guest + i * kPageSize, kPageSize);
      std::memcpy(staging + i * kPageSize, bytes_[slot].data(), kPageSize);
    }
    return true;
  }

  void Invalidate(uint32_t address, uint32_t size) {
    if (size >= kSlotCount * kPageSize) {
      Clear();
    } else if (size) {
      const uint32_t last = (address + size - 1) / kPageSize;
      for (uint32_t page = address / kPageSize; page <= last; ++page) {
        uint32_t& tag = tags_[lookup_[page % lookup_.size()]];
        if (tag == page + 1) {
          tag = 0;
        }
      }
    }
  }

  void Clear() { tags_.fill(0); }

 private:
  bool Matches(uint32_t first, uint32_t count, const uint8_t* guest) const {
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t page = first + i;
      const uint16_t slot = lookup_[page % lookup_.size()];
      if (tags_[slot] != page + 1 ||
          std::memcmp(bytes_[slot].data(), guest + i * kPageSize, kPageSize) != 0) {
        return false;
      }
    }
    return true;
  }

  static constexpr uint32_t kSlotCount = (8u << 20) / kPageSize;
  // One candidate slot per page of the 512 MiB guest physical buffer. Eviction
  // only changes the slot tag. Stale candidates can never match the full page number.
  std::array<uint16_t, (512u << 20) / kPageSize> lookup_{};
  std::array<uint32_t, kSlotCount> tags_{};
  uint16_t next_slot_ = 0;
  std::array<std::array<uint8_t, kPageSize>, kSlotCount> bytes_;
};

}  // namespace rex::graphics::vulkan
