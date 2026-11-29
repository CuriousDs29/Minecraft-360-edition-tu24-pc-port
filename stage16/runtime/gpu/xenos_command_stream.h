#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <span>
#include <vector>
#include "xenos_pm4_processor.h"
namespace xenos {
class GuestGpuMemory;
class CommandStreamExecutor {
 public:
  enum class Status { kOk, kMemoryFault, kMalformedIndirectBuffer, kDepthLimit, kByteBudgetExceeded, kCycleDetected, kPm4Error };
  struct Options { size_t max_depth=16; size_t max_total_bytes=16u*1024u*1024u; size_t max_buffer_bytes=4u*1024u*1024u; };
  struct Result { Status status=Status::kOk; size_t buffers_executed=0; size_t total_bytes=0; size_t total_packets=0; Pm4Processor::Result pm4{}; std::string message; explicit operator bool() const { return status==Status::kOk; } };
  CommandStreamExecutor(const GuestGpuMemory& memory, Pm4Processor::Callbacks callbacks = {});
  CommandStreamExecutor(const GuestGpuMemory& memory, Pm4Processor::Callbacks callbacks, Options options);
  Result Execute(uint32_t gpu_address, size_t byte_length);
  Result ExecuteBytes(std::span<const uint8_t> bytes);
 private:
  struct ActiveBuffer { uint32_t address; size_t bytes; };
  bool ExecuteBuffer(uint32_t address,size_t byte_length,size_t depth,Result& result);
  bool ExecuteSpan(std::span<const uint8_t> bytes,size_t depth,Result& result);
  bool ExecuteIndirect(std::span<const uint32_t> payload,size_t depth,Result& result);
  const GuestGpuMemory& memory_; Pm4Processor::Callbacks callbacks_; Options options_; std::vector<ActiveBuffer> active_;
};
}  // namespace xenos
