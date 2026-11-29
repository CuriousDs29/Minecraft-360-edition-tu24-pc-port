#include "xenos_command_stream.h"
#include "xenos_gpu_memory.h"
#include <utility>
namespace xenos {
namespace { constexpr uint32_t kIndirectBufferLengthMask=0x000FFFFFu; }
CommandStreamExecutor::CommandStreamExecutor(const GuestGpuMemory& memory,Pm4Processor::Callbacks callbacks)
 : CommandStreamExecutor(memory,std::move(callbacks),Options{}) {}
CommandStreamExecutor::CommandStreamExecutor(const GuestGpuMemory& memory,Pm4Processor::Callbacks callbacks,Options options)
 : memory_(memory),callbacks_(std::move(callbacks)),options_(options) {}
CommandStreamExecutor::Result CommandStreamExecutor::Execute(uint32_t address,size_t length) {
 Result result; active_.clear();
 if(!ExecuteBuffer(address,length,0,result)&&result.status==Status::kOk){result.status=Status::kPm4Error;result.message="PM4 command execution failed";}
 return result;
}
CommandStreamExecutor::Result CommandStreamExecutor::ExecuteBytes(std::span<const uint8_t> bytes) {
 Result result; active_.clear();
 if(bytes.empty()||(bytes.size()&3u)!=0||bytes.size()>options_.max_buffer_bytes){result.status=Status::kMalformedIndirectBuffer;result.message="primary stream must be nonempty, dword-aligned, and within per-buffer limit";return result;}
 if(bytes.size()>options_.max_total_bytes){result.status=Status::kByteBudgetExceeded;result.message="command stream exceeded total execution byte budget";return result;}
 result.total_bytes=bytes.size(); result.buffers_executed=1; ExecuteSpan(bytes,0,result); return result;
}
bool CommandStreamExecutor::ExecuteBuffer(uint32_t address,size_t length,size_t depth,Result& result) {
 if(depth>options_.max_depth){result.status=Status::kDepthLimit;result.message="indirect-buffer nesting limit exceeded";return false;}
 if(length==0||(length&3u)!=0||length>options_.max_buffer_bytes){result.status=Status::kMalformedIndirectBuffer;result.message="command buffer length must be nonzero, dword-aligned, and within per-buffer limit";return false;}
 if(result.total_bytes>options_.max_total_bytes||length>options_.max_total_bytes-result.total_bytes){result.status=Status::kByteBudgetExceeded;result.message="command stream exceeded total execution byte budget";return false;}
 for(const auto& active:active_) if(active.address==address&&active.bytes==length){result.status=Status::kCycleDetected;result.message="cyclic indirect-buffer reference detected";return false;}
 const auto bytes=memory_.Resolve(address,length);
 if(bytes.empty()){result.status=Status::kMemoryFault;result.message="command buffer points outside mapped guest GPU memory";return false;}
 result.total_bytes+=length; ++result.buffers_executed; active_.push_back({address,length});
 const bool ok=ExecuteSpan(bytes,depth,result); active_.pop_back(); return ok;
}
bool CommandStreamExecutor::ExecuteSpan(std::span<const uint8_t> bytes,size_t depth,Result& result) {
 Pm4Processor::Callbacks callbacks=callbacks_;
 callbacks.indirect_buffer=[this,depth,&result](std::span<const uint32_t> payload){return ExecuteIndirect(payload,depth+1,result);};
 Pm4Processor processor(std::move(callbacks)); const auto pm4=processor.Process(bytes);
 result.total_packets+=pm4.packets; result.pm4=pm4;
 if(!pm4){if(result.status==Status::kOk){result.status=Status::kPm4Error;result.message=pm4.message;}return false;} return true;
}
bool CommandStreamExecutor::ExecuteIndirect(std::span<const uint32_t> payload,size_t depth,Result& result) {
 if(payload.size()!=2||(payload[1]&~kIndirectBufferLengthMask)!=0){result.status=Status::kMalformedIndirectBuffer;result.message="INDIRECT_BUFFER packet must contain address and a 20-bit dword count";return false;}
 const uint32_t count=payload[1]&kIndirectBufferLengthMask;
 if(count==0){result.status=Status::kMalformedIndirectBuffer;result.message="INDIRECT_BUFFER packet has invalid dword count";return false;}
 return ExecuteBuffer(payload[0],static_cast<size_t>(count)*4u,depth,result);
}
}  // namespace xenos
