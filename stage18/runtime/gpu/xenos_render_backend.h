#pragma once
#include <cstdint>
#include <memory>
#include <span>
#include "xenos_pipeline_state.h"
namespace xenos {
struct XenosDrawPacket { uint32_t pm4_opcode=0; std::span<const uint32_t> payload; };
class XenosRenderBackend {
 public: virtual ~XenosRenderBackend()=default; virtual bool BeginFrame()=0;
 virtual bool Draw(const XenosPipelineState&,const XenosDrawPacket&)=0; virtual bool Present()=0;
};
// A concrete Vulkan renderer supplies this recorder, owning VkDevice,
// VkCommandBuffer, pipeline/descriptor caches, render targets and swapchain.
class VulkanCommandRecorder {
 public: virtual ~VulkanCommandRecorder()=default; virtual bool BeginVulkanFrame()=0;
 virtual bool RecordXenosDraw(const XenosPipelineState&,const XenosDrawPacket&)=0;
 virtual bool PresentVulkanFrame()=0;
};
class VulkanRenderBackend final: public XenosRenderBackend {
 public: explicit VulkanRenderBackend(VulkanCommandRecorder& r):recorder_(r){}
 bool BeginFrame() override{return recorder_.BeginVulkanFrame();}
 bool Draw(const XenosPipelineState& s,const XenosDrawPacket& d) override{return recorder_.RecordXenosDraw(s,d);}
 bool Present() override{return recorder_.PresentVulkanFrame();}
 private: VulkanCommandRecorder& recorder_;
};
class XenosRenderBridge {
 public: explicit XenosRenderBridge(XenosRenderBackend&);
 Pm4Processor::Callbacks MakeCallbacks();
 const XenosRegisterState& RegisterState() const{return *registers_;}
 std::shared_ptr<XenosRegisterState> RegisterStatePtr() const{return registers_;}
 bool BeginFrame(){return backend_.BeginFrame();}
 private: XenosRenderBackend& backend_; std::shared_ptr<XenosRegisterState> registers_;
};
} // namespace xenos
