#include "../runtime/gpu/xenos_command_stream.h"
#include "../runtime/gpu/xenos_gpu_memory.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <sys/mman.h>
static void Be(uint8_t* out,uint32_t v){out[0]=uint8_t(v>>24);out[1]=uint8_t(v>>16);out[2]=uint8_t(v>>8);out[3]=uint8_t(v);}
static uint32_t Type3(uint32_t op,uint32_t n){return (3u<<30)|((n-1)<<16)|(op<<8);}
int main(){
 constexpr size_t n=1u<<20;
 auto* guest=static_cast<uint8_t*>(mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0));
 assert(guest!=MAP_FAILED);
 xenos::GuestGpuMemory memory(guest,n);
 unsigned draws=0;
 xenos::Pm4Processor::Callbacks cb;
 cb.draw=[&](uint32_t,std::span<const uint32_t>){++draws;return true;};
 xenos::CommandStreamExecutor exec(memory,cb);
 Be(guest+0x1000,Type3(0x3F,2));Be(guest+0x1004,0x2000);Be(guest+0x1008,4);
 Be(guest+0x2000,0x21);Be(guest+0x2004,0x12345678);Be(guest+0x2008,Type3(0x22,1));Be(guest+0x200C,0xA5A5A5A5);
 auto r=exec.Execute(0x1000,12);
 assert(r.status==xenos::CommandStreamExecutor::Status::kOk&&r.buffers_executed==2&&draws==1);
 assert(exec.RegisterState()->Read(0x21)==0x12345678);
 assert(exec.RegisterState()->Revision()==1);
 auto dirty=exec.RegisterState()->ConsumeDirtyRanges();
 assert(dirty.size()==1&&dirty[0].first==0x21&&dirty[0].count==1);
 xenos::RingBuffer ring;assert(ring.Configure(memory,0x8000,16));
 Be(guest+0x8000,Type3(0x3F,2));Be(guest+0x8004,0x2000);Be(guest+0x8008,4);
 assert(ring.SetWritePointer(12));
 auto drained=ring.Drain(memory,exec);
 assert(drained.status==xenos::RingBuffer::Status::kOk&&draws==2);
 Be(guest+0x4000,Type3(0x3F,2));Be(guest+0x4004,0x4000);Be(guest+0x4008,3);
 r=exec.Execute(0x4000,12);assert(r.status==xenos::CommandStreamExecutor::Status::kCycleDetected);
 munmap(guest,n);
 std::puts("Stage 16/17 test passed: nested buffers, persistent registers, ring drain and cycle checks");
}