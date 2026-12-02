#pragma once

#include "xenos_render_backend.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <utility>
#include <vector>

namespace xenos {

// Bounded diagnostic queue at the Xenos-to-Vulkan boundary. It preserves the
// raw PM4 payload and normalized register snapshot for later shader, vertex,
// texture, and EDRAM translation. Capturing is not rendering.
struct CapturedXenosDraw {
  uint64_t sequence = 0;
  XenosPipelineState state{};
  uint32_t pm4_opcode = 0;
  std::vector<uint32_t> payload;
};

class XenosDrawCapture {
 public:
  explicit XenosDrawCapture(size_t capacity = 1024) : capacity_(capacity) {}

  bool Record(const XenosPipelineState& state, const XenosDrawPacket& draw) {
    CapturedXenosDraw captured;
    captured.state = state;
    captured.pm4_opcode = draw.pm4_opcode;
    captured.payload.assign(draw.payload.begin(), draw.payload.end());
    std::lock_guard<std::mutex> lock(mutex_);
    if (capacity_ == 0) { ++dropped_; return false; }
    captured.sequence = next_sequence_++;
    if (draws_.size() == capacity_) {
      draws_.pop_front();
      ++dropped_;
    }
    draws_.push_back(std::move(captured));
    return true;
  }

  size_t Size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return draws_.size();
  }

  uint64_t DroppedCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
  }

  std::vector<CapturedXenosDraw> Snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {draws_.begin(), draws_.end()};
  }

  void Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    draws_.clear();
    dropped_ = 0;
  }

 private:
  const size_t capacity_;
  mutable std::mutex mutex_;
  std::deque<CapturedXenosDraw> draws_;
  uint64_t next_sequence_ = 1;
  uint64_t dropped_ = 0;
};

}  // namespace xenos
