#include "../runtime/gpu/xenos_command_stream.h"
#include "../runtime/gpu/xenos_gpu_memory.h"
#include "../runtime/gpu/xenos_render_backend.h"
#include <cassert>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <sys/mman.h>
namespace {
void Be(uint8_t* p,uint32_t v){p[0]=uint8_t(v>>24);p[1]=uint8_t(v>>16);p[2]=uint8_t(v>>8);p[3]=uint8_t(v);}
uint32_t T0(uint32_t r){return r&0x7FFF;}
uint32_t T3(uint32_t op,uint32_t n=1){return (3u<<30)|((n-1)<<16)|(op<<8);}
class Recorder final:public xenos::VulkanCommandRecorder{
 public: bool BeginVulkanFrame()override{++begins;return true;}
 bool RecordXenosDraw(const xenos::XenosPipelineState& s,const xenos::XenosDrawPacket& d)override{++draws;state=s;opcode=d.pm4_opcode;payload=d.payload.size();return true;}
 bool PresentVulkanFrame()override{++presents;return true;}
 unsigned begins=0,draws=0,presents=0;uint32_t opcode=0;size_t payload=0;xenos::XenosPipelineState state{};
};
}
int main(){
 constexpr size_t n=1u<<20;auto* guest=static_cast<uint8_t*>(mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0));assert(guest!=MAP_FAILED);
 xenos::GuestGpuMemory mem(guest,n);Recorder rec;xenos::VulkanRenderBackend vk(rec);xenos::XenosRenderBridge bridge(vk);assert(bridge.BeginFrame());
 xenos::CommandStreamExecutor exec(mem,bridge.MakeCallbacks(),bridge.RegisterStatePtr(),xenos::CommandStreamExecutor::Options{});
 size_t o=0x2000;auto wr=[&](uint32_t r,uint32_t v){Be(guest+o,T0(r));o+=4;Be(guest+o,v);o+=4;};
 wr(0x21FC,(3u<<16)|(1u<<11)|(2u<<6)|4u);wr(0x2200,(1u<<1)|(1u<<2)|(3u<<4));
 wr(0x2201,2u|(1u<<5)|(3u<<8)|(2u<<16)|(1u<<21)|(4u<<24));wr(0x2104,0xFFFF);
 wr(0x2202,(1u<<3)|5u);wr(0x2204,1u<<16);wr(0x2205,0x1234);wr(0x2206,0x55);
 wr(0x210F,std::bit_cast<uint32_t>(320.f));wr(0x2110,std::bit_cast<uint32_t>(320.f));
 wr(0x2111,std::bit_cast<uint32_t>(-180.f));wr(0x2112,std::bit_cast<uint32_t>(180.f));
 wr(0x2113,std::bit_cast<uint32_t>(.5f));wr(0x2114,std::bit_cast<uint32_t>(.5f));
 wr(0x2180,0xABCDEF01);wr(0x21F7,0x11110000);wr(0x21F6,0x22220000);wr(0x2208,7);
 Be(guest+o,T3(0x22));o+=4;Be(guest+o,0xCAFEBABE);o+=4;
 const uint32_t count=uint32_t((o-0x2000)/4);Be(guest+0x1000,T3(0x3F,2));Be(guest+0x1004,0x2000);Be(guest+0x1008,count);
 Be(guest+0x100C,T3(0x64));Be(guest+0x1010,0);
 auto result=exec.Execute(0x1000,20);assert(result.status==xenos::CommandStreamExecutor::Status::kOk);
 assert(rec.begins==1&&rec.draws==1&&rec.presents==1&&rec.opcode==0x22&&rec.payload==1);
 assert(rec.state.primitive_type==4&&rec.state.source_select==2&&rec.state.indexed&&rec.state.index_count==3);
 assert(rec.state.depth_test_enable&&rec.state.depth_write_enable&&rec.state.depth_compare==3&&!rec.state.stencil_enable);
 assert(rec.state.color_mask==0xFFFF&&rec.state.alpha_test_enable&&rec.state.alpha_compare==5&&rec.state.clip_disable);
 assert(rec.state.viewport_x_scale==320.f&&rec.state.viewport_y_scale==-180.f);
 assert(rec.state.program_control==0xABCDEF01&&rec.state.vertex_shader_program==0x11110000&&rec.state.pixel_shader_program==0x22220000&&rec.state.edram_mode_control==7);
 munmap(guest,n);std::puts("stage 18 pipeline/backend test passed: nested PM4 state forwarded through Vulkan adapter");
}
