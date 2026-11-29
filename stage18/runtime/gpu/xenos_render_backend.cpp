#include "xenos_render_backend.h"
namespace xenos {
XenosRenderBridge::XenosRenderBridge(XenosRenderBackend& b):backend_(b),registers_(std::make_shared<XenosRegisterState>()){}
Pm4Processor::Callbacks XenosRenderBridge::MakeCallbacks(){
 Pm4Processor::Callbacks c;
 c.draw=[this](uint32_t op,std::span<const uint32_t> p){
  const auto state=XenosPipelineState::Capture(*registers_);
  return backend_.Draw(state,XenosDrawPacket{op,p});
 };
 c.swap=[this](){return backend_.Present();};
 return c;
}
} // namespace xenos
