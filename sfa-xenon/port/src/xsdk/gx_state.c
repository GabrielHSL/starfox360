#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

#include "xsdk_gx_frame.h"

static XsdkRasterState sRasterState;
static XsdkBlendState sBlendState;

void fhGXApplyViewport(f32 left, f32 top, f32 width, f32 height, f32 nearz, f32 farz) {
  xsdk_gpu_set_viewport(left, top, width, height, nearz, farz);
  fhGXFrameSetSize((uint32_t)width, (uint32_t)height);
}

void fhGXApplyCull(GXCullMode mode) {
  XsdkRaster setting;
  setting.cull = XSDK_CULL_NONE;
  if (mode == GX_CULL_FRONT) {
    setting.cull = XSDK_CULL_FRONT;
  } else if (mode == GX_CULL_BACK) {
    setting.cull = XSDK_CULL_BACK;
  } else if (mode == GX_CULL_ALL) {
    setting.cull = XSDK_CULL_FRONT;
  }
  setting.front_clockwise = true;
  setting.depth_bias = 0.0f;
  setting.depth_bias_slope = 0.0f;
  setting.fill = XSDK_FILL_SOLID;
  xsdk_gpu_raster_state(&sRasterState, &setting);
  xsdk_gpu_set_raster(&sRasterState);
}

void fhGXApplyZMode(GXBool compare, GXCompare func, GXBool update) {
  XsdkDepthStencil setting;
  XsdkDepthStencilState state;

  memset(&setting, 0, sizeof(setting));
  setting.depth_test = compare != GX_FALSE;
  setting.depth_write = update != GX_FALSE;
  setting.depth_compare = XSDK_COMPARE_LESS_EQUAL;
  if (func == GX_NEVER) setting.depth_compare = XSDK_COMPARE_NEVER;
  else if (func == GX_LESS) setting.depth_compare = XSDK_COMPARE_LESS;
  else if (func == GX_EQUAL) setting.depth_compare = XSDK_COMPARE_EQUAL;
  else if (func == GX_LEQUAL) setting.depth_compare = XSDK_COMPARE_LESS_EQUAL;
  else if (func == GX_GREATER) setting.depth_compare = XSDK_COMPARE_GREATER;
  else if (func == GX_NEQUAL) setting.depth_compare = XSDK_COMPARE_NOT_EQUAL;
  else if (func == GX_GEQUAL) setting.depth_compare = XSDK_COMPARE_GREATER_EQUAL;
  else if (func == GX_ALWAYS) setting.depth_compare = XSDK_COMPARE_ALWAYS;

  xsdk_gpu_depth_stencil_state(&state, &setting);
  xsdk_gpu_set_depth_stencil(&state);
}

void fhGXApplyBlend(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op) {
  XsdkBlend setting;
  (void)type;
  (void)op;

  memset(&setting, 0, sizeof(setting));
  setting.color_source = XSDK_BLEND_ONE;
  setting.color_dest = XSDK_BLEND_ZERO;
  setting.color_op = XSDK_BLEND_OP_ADD;
  setting.alpha_source = XSDK_BLEND_ONE;
  setting.alpha_dest = XSDK_BLEND_ZERO;
  setting.alpha_op = XSDK_BLEND_OP_ADD;
  setting.write_mask = XSDK_WRITE_ALL;

  if (src == GX_BL_SRCALPHA) setting.color_source = XSDK_BLEND_SRC_ALPHA;
  if (src == GX_BL_INVSRCALPHA) setting.color_source = XSDK_BLEND_ONE_MINUS_SRC_ALPHA;
  if (dst == GX_BL_INVSRCALPHA) setting.color_dest = XSDK_BLEND_ONE_MINUS_SRC_ALPHA;
  if (dst == GX_BL_SRCALPHA) setting.color_dest = XSDK_BLEND_SRC_ALPHA;

  xsdk_gpu_blend_state(&sBlendState, &setting);
  xsdk_gpu_set_blend(&sBlendState);
}
