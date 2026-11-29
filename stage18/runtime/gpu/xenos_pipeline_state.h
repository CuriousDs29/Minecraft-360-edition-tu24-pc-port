#pragma once
#include <cstdint>
#include "xenos_pm4_processor.h"
namespace xenos {
struct XenosPipelineState {
 uint64_t register_revision=0;
 uint32_t draw_initiator=0,primitive_type=0,source_select=0,major_mode=0;
 bool indexed=false; uint32_t index_count=0;
 uint32_t depth_control_raw=0; bool depth_test_enable=false,depth_write_enable=false;
 uint32_t depth_compare=0; bool stencil_enable=false;
 uint32_t blend_control_raw=0,color_source_blend=0,color_blend_op=0,color_dest_blend=0;
 uint32_t alpha_source_blend=0,alpha_blend_op=0,alpha_dest_blend=0;
 uint32_t color_mask=0,color_control_raw=0; bool alpha_test_enable=false; uint32_t alpha_compare=0;
 uint32_t raster_control_raw=0,clip_control_raw=0; bool clip_disable=false;
 uint32_t viewport_control_raw=0;
 float viewport_x_scale=0,viewport_x_offset=0,viewport_y_scale=0,viewport_y_offset=0,viewport_z_scale=0,viewport_z_offset=0;
 uint32_t program_control=0,vertex_shader_program=0,pixel_shader_program=0,edram_mode_control=0;
 static XenosPipelineState Capture(const XenosRegisterState& registers);
};
} // namespace xenos
