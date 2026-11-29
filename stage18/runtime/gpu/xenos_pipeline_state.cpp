#include "xenos_pipeline_state.h"
#include <bit>
namespace xenos {
namespace {
constexpr uint32_t kVgtDrawInitiator=0x21FC,kRbColorMask=0x2104,kSqProgramControl=0x2180;
constexpr uint32_t kVertexShaderProgram=0x21F7,kPixelShaderProgram=0x21F6,kDepthControl=0x2200;
constexpr uint32_t kBlendControl0=0x2201,kColorControl=0x2202,kClipControl=0x2204;
constexpr uint32_t kRasterControl=0x2205,kViewportControl=0x2206,kEdramModeControl=0x2208;
constexpr uint32_t kViewportXScale=0x210F;
}
XenosPipelineState XenosPipelineState::Capture(const XenosRegisterState& r) {
 XenosPipelineState s; s.register_revision=r.Revision();
 s.draw_initiator=r.Read(kVgtDrawInitiator); s.primitive_type=s.draw_initiator&0x3F;
 s.source_select=(s.draw_initiator>>6)&3; s.major_mode=(s.draw_initiator>>8)&3;
 s.indexed=((s.draw_initiator>>11)&1)!=0; s.index_count=(s.draw_initiator>>16)&0xFFFF;
 s.depth_control_raw=r.Read(kDepthControl); s.stencil_enable=(s.depth_control_raw&1)!=0;
 s.depth_test_enable=((s.depth_control_raw>>1)&1)!=0; s.depth_write_enable=((s.depth_control_raw>>2)&1)!=0;
 s.depth_compare=(s.depth_control_raw>>4)&7;
 s.blend_control_raw=r.Read(kBlendControl0); s.color_source_blend=s.blend_control_raw&0x1F;
 s.color_blend_op=(s.blend_control_raw>>5)&7; s.color_dest_blend=(s.blend_control_raw>>8)&0x1F;
 s.alpha_source_blend=(s.blend_control_raw>>16)&0x1F; s.alpha_blend_op=(s.blend_control_raw>>21)&7;
 s.alpha_dest_blend=(s.blend_control_raw>>24)&0x1F;
 s.color_mask=r.Read(kRbColorMask)&0xFFFF; s.color_control_raw=r.Read(kColorControl);
 s.alpha_compare=s.color_control_raw&7; s.alpha_test_enable=((s.color_control_raw>>3)&1)!=0;
 s.raster_control_raw=r.Read(kRasterControl); s.clip_control_raw=r.Read(kClipControl);
 s.clip_disable=((s.clip_control_raw>>16)&1)!=0; s.viewport_control_raw=r.Read(kViewportControl);
 s.viewport_x_scale=std::bit_cast<float>(r.Read(kViewportXScale));
 s.viewport_x_offset=std::bit_cast<float>(r.Read(kViewportXScale+1));
 s.viewport_y_scale=std::bit_cast<float>(r.Read(kViewportXScale+2));
 s.viewport_y_offset=std::bit_cast<float>(r.Read(kViewportXScale+3));
 s.viewport_z_scale=std::bit_cast<float>(r.Read(kViewportXScale+4));
 s.viewport_z_offset=std::bit_cast<float>(r.Read(kViewportXScale+5));
 s.program_control=r.Read(kSqProgramControl); s.vertex_shader_program=r.Read(kVertexShaderProgram);
 s.pixel_shader_program=r.Read(kPixelShaderProgram); s.edram_mode_control=r.Read(kEdramModeControl);
 return s;
}
} // namespace xenos
