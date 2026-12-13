#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include "xsdk_gx_frame.h"
#include "xsdk_gx_capture.h"
#include "xsdk_gx_matrix.h"
#include "xsdk_gx_attributes.h"
#include "xsdk_gx_pm4_demo.h"
#include "xsdk_gx_vertex_stream.h"
#include "xsdk_gx_texture.h"
#include "xsdk_gx_tev.h"
#include "xsdk_gx_draw.h"

void GXBegin(GXPrimitive type, GXVtxFmt vtxfmt, u16 nverts) {
  fhGXCaptureBegin(type, vtxfmt, nverts);
  fhGXDrawBegin(type, nverts);
}
void GXBeginDisplayList(void* list, u32 size) {}
void GXCallDisplayList(const void* list, u32 nbytes) {}
void GXClearVtxDesc(void) {
  fhGXAttributesInit();
}
void GXColor1x16(u16 index) {}
void GXColor4u8(u8 r, u8 g, u8 b, u8 a) {
  fhGXCaptureColor(r, g, b, a);
}
void GXCopyDisp(void* dest, GXBool clear) {
  (void)dest;
  if (clear) {
    fhGXFrameClearPresent();
  }
}
void GXCopyTex(void* dest, GXBool clear) {}
void GXDrawTorus(f32 rc, u8 numc, u8 numt) {}
void GXEnableTexOffsets(GXTexCoordID coord, GXBool line_enable, GXBool point_enable) {}
u32 GXEndDisplayList(void) { return 0; }
void GXFlush(void) {
  fhGXCaptureEnd();
  fhGXVertexStreamReset();
  {
    u32 captureCount = fhGXCaptureVertexCount();
    xsdk_gpu_set_target(1280, 720);
    if (captureCount >= 3) {
      (void)fhGXVertexStreamUploadCapture();
      {
        u32 drawCount = (fhGXCapturePrimitive() == GX_QUADS) ? 6u : captureCount;
        fhGXVertexStreamSet(fhGXDrawPrimitive((GXPrimitive)fhGXCapturePrimitive()), drawCount);
      }
    } else if (captureCount == 0) {
      u32 nverts = fhGXDrawVertexCount();
      if (nverts > 0 && fhGXVertexStreamUploadArrays(nverts) != 0) {
        fhGXVertexStreamSet(fhGXDrawPrimitive((GXPrimitive)fhGXCapturePrimitive()), nverts);
      }
    }
  }
  fhGXMatrixApplyConstants();
  fhGXFrameStats();
  fhGXCaptureStats();
  fhGXAttributesStats((GXVtxFmt)fhGXCaptureVtxFmt());
  fhGXTevStats();
  fhGXDrawSubmit();
}
void GXGetFifoPtrs(GXFifoObj* fifo, void** readPtr, void** writePtr) {
  (void)fifo;
  if (readPtr != NULL) {
    *readPtr = NULL;
  }
  if (writePtr != NULL) {
    *writePtr = NULL;
  }
}
void GXGetGPStatus(GXBool* overhi, GXBool* underlow, GXBool* readIdle, GXBool* cmdIdle, GXBool* brkpt) {}
void GXGetScissor(u32* left, u32* top, u32* wd, u32* ht) {}
u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mipmap, u8 max_lod) {
  s32 shiftX = 0;
  s32 shiftY = 0;
  u32 bitSize;
  u32 bufLen = 0;
  switch (format) {
  case GX_TF_I4:
  case GX_TF_C4:
  case GX_TF_CMPR:
  case GX_CTF_R4:
  case GX_CTF_Z4:
    shiftX = 3;
    shiftY = 3;
    break;
  case GX_TF_I8:
  case GX_TF_IA4:
  case GX_TF_C8:
  case GX_TF_Z8:
  case GX_CTF_RA4:
  case GX_CTF_A8:
  case GX_CTF_R8:
  case GX_CTF_G8:
  case GX_CTF_B8:
  case GX_CTF_Z8M:
  case GX_CTF_Z8L:
    shiftX = 3;
    shiftY = 2;
    break;
  case GX_TF_IA8:
  case GX_TF_RGB565:
  case GX_TF_RGB5A3:
  case GX_TF_RGBA8:
  case GX_TF_C14X2:
  case GX_TF_Z16:
  case GX_TF_Z24X8:
  case GX_CTF_RA8:
  case GX_CTF_RG8:
  case GX_CTF_GB8:
  case GX_CTF_Z16L:
    shiftX = 2;
    shiftY = 2;
    break;
  default:
    break;
  }
  bitSize = format == GX_TF_RGBA8 || format == GX_TF_Z24X8 ? 64 : 32;
  if (mipmap) {
    while (max_lod != 0) {
      u32 tileX = ((width + (1 << shiftX) - 1) >> shiftX);
      u32 tileY = ((height + (1 << shiftY) - 1) >> shiftY);
      bufLen += bitSize * tileX * tileY;
      if (width == 1 && height == 1) {
        return bufLen;
      }
      width = (width < 2) ? 1 : width / 2;
      height = (height < 2) ? 1 : height / 2;
      --max_lod;
    }
  } else {
    u32 tileX = ((width + (1 << shiftX) - 1) >> shiftX);
    u32 tileY = ((height + (1 << shiftY) - 1) >> shiftY);
    bufLen = bitSize * tileX * tileY;
  }
  return bufLen;
}
GXTexFmt GXGetTexObjFmt(const GXTexObj* tex_obj) {
  if (tex_obj == NULL) {
    return GX_TF_I4;
  }
  return (GXTexFmt)tex_obj->dummy[1];
}
u16 GXGetTexObjHeight(const GXTexObj* tex_obj) {
  if (tex_obj == NULL) {
    return 0;
  }
  return (u16)(tex_obj->dummy[2] >> 16);
}
u16 GXGetTexObjWidth(const GXTexObj* tex_obj) {
  if (tex_obj == NULL) {
    return 0;
  }
  return (u16)(tex_obj->dummy[2] & 0xffff);
}
GXFifoObj* GXInit(void* base, u32 size) {
  (void)base;
  (void)size;
  fhGXMatrixInit();
  fhGXAttributesInit();
  fhGXTextureInit();
  fhGXTevInit();
  (void)fhGXPM4DemoInit();
  {
    static GXFifoObj sFifo;
    return &sFifo;
  }
}
void GXInitFifoBase(GXFifoObj* fifo, void* base, u32 size) {}
void GXInitLightAttn(GXLightObj* lt_obj, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2) {}
void GXInitLightAttnA(GXLightObj* lt_obj, f32 a0, f32 a1, f32 a2) {}
void GXInitLightAttnK(GXLightObj* lt_obj, f32 k0, f32 k1, f32 k2) {}
void GXInitLightColor(GXLightObj* lt_obj, GXColor color) {}
void GXInitLightDir(GXLightObj* lt_obj, f32 nx, f32 ny, f32 nz) {}
void GXInitLightDistAttn(GXLightObj* lt_obj, f32 ref_distance, f32 ref_brightness, GXDistAttnFn dist_func) {}
void GXInitLightPos(GXLightObj* lt_obj, f32 x, f32 y, f32 z) {}
void GXInitLightSpot(GXLightObj* lt_obj, f32 cutoff, GXSpotFn spot_func) {}
void GXInitSpecularDir(GXLightObj* lt_obj, f32 nx, f32 ny, f32 nz) {}
void GXInitTexObj(GXTexObj* obj, const void* data, u16 width, u16 height, GXTexFmt format, GXTexWrapMode wrapS,
                  GXTexWrapMode wrapT, GXBool mipmap) {
  (void)mipmap;
  fhGXTextureCreate(obj, data, width, height, format, wrapS, wrapT);
}
void GXInitTexObjLOD(GXTexObj* obj, GXTexFilter min_filt, GXTexFilter mag_filt, f32 min_lod, f32 max_lod, f32 lod_bias,
                     GXBool bias_clamp, GXBool do_edge_lod, GXAnisotropy max_aniso) {
  (void)obj;
  (void)min_filt;
  (void)mag_filt;
  (void)min_lod;
  (void)max_lod;
  (void)lod_bias;
  (void)bias_clamp;
  (void)do_edge_lod;
  (void)max_aniso;
}
void GXInitTexObjUserData(GXTexObj* obj, void* user_data) {}
void GXInvalidateTexAll() {
  fhGXTextureInit();
}
void GXInvalidateVtxCache(void) {}
void GXLoadLightObjImm(GXLightObj* lt_obj, GXLightID light) {}
void GXLoadNrmMtxImm(const void* mtx, u32 id) {
  fhGXMatrixLoadNormal(mtx, id);
}
void GXLoadPosMtxImm(const void* mtx, u32 id) {
  fhGXMatrixLoadPosition(mtx, id);
}
void GXLoadTexMtxImm(const void* mtx, u32 id, GXTexMtxType type) {}
void GXLoadTexObj(GXTexObj* obj, GXTexMapID id) {
  fhGXTextureLoad(obj, id);
}
void GXNormal3f32(f32 x, f32 y, f32 z) {
  fhGXCaptureNormal(x, y, z);
}
void GXNormal3s8(s8 x, s8 y, s8 z) {}
void GXPeekZ(u16 x, u16 y, u32* z) {}
void GXPixModeSync(void) {}
void GXPosition1x16(u16 index) {}
void GXPosition1x8(u8 index) {}
void GXPosition3f32(f32 x, f32 y, f32 z) {
  fhGXCapturePosition(x, y, z);
}
void GXPosition3s16(s16 x, s16 y, s16 z) {
  fhGXCapturePosition((f32)x, (f32)y, (f32)z);
}
void GXSetAlphaCompare(GXCompare comp0, u8 ref0, GXAlphaOp op, GXCompare comp1, u8 ref1) {}
void GXSetAlphaUpdate(GXBool update_enable) {}
void GXSetArray(GXAttr attr, const void* data, u32 size, u8 stride, bool le) {
  fhGXSetArray(attr, data, size, stride, le);
}
void GXSetBlendMode(GXBlendMode type, GXBlendFactor src_factor, GXBlendFactor dst_factor, GXLogicOp op) {
  fhGXApplyBlend(type, src_factor, dst_factor, op);
}
void GXSetChanAmbColor(GXChannelID chan, GXColor amb_color) {}
void GXSetChanCtrl(GXChannelID chan, GXBool enable, GXColorSrc amb_src, GXColorSrc mat_src, u32 light_mask,
                   GXDiffuseFn diff_fn, GXAttnFn attn_fn) {}
void GXSetChanMatColor(GXChannelID chan, GXColor mat_color) {}
void GXSetColorUpdate(GXBool update_enable) {}
void GXSetCopyClear(GXColor clear_clr, u32 clear_z) {
  fhGXFrameSetClear(clear_clr, clear_z);
}
void GXSetCopyFilter(GXBool aa, u8 sample_pattern[12][2], GXBool vf, u8 vfilter[7]) {}
void GXSetCPUFifo(GXFifoObj* fifo) {}
void GXSetCullMode(GXCullMode mode) {
  fhGXApplyCull(mode);
}
void GXSetCurrentMtx(u32 id) {
  fhGXMatrixSetCurrent(id);
}
void GXSetDispCopyDst(u16 wd, u16 ht) {}
void GXSetDispCopyGamma(GXGamma gamma) {}
void GXSetDispCopySrc(u16 left, u16 top, u16 wd, u16 ht) {}
u32 GXSetDispCopyYScale(f32 vscale) { return 0; }
void GXSetDither(GXBool dither) {}
void GXSetFieldMode(GXBool field_mode, GXBool half_aspect_ratio) {}
void GXSetFog(GXFogType type, f32 startz, f32 endz, f32 nearz, f32 farz, GXColor color) {}
void GXSetGPFifo(GXFifoObj* fifo) {}
void GXSetIndTexCoordScale(GXIndTexStageID indStage, GXIndTexScale scaleS, GXIndTexScale scaleT) {}
void GXSetIndTexMtx(GXIndTexMtxID mtx_sel, const void* offset, s8 scale_exp) {}
void GXSetIndTexOrder(GXIndTexStageID ind_stage, GXTexCoordID tex_coord, GXTexMapID tex_map) {}
void GXSetLineWidth(u8 width, GXTexOffset texOffsets) {}
void GXSetNumChans(u8 nChans) {
  fhGXTevSetNumChans(nChans);
}
void GXSetNumIndStages(u8 nIndStages) {}
void GXSetNumTevStages(u8 nStages) {
  fhGXTevSetNumStages(nStages);
}
void GXSetNumTexGens(u8 nTexGens) {
  fhGXTevSetNumTexGens(nTexGens);
}
void GXSetPixelFmt(GXPixelFmt pix_fmt, GXZFmt16 z_fmt) {}
void GXSetPointSize(u8 pointSize, GXTexOffset texOffsets) {}
void GXSetProjection(const void* mtx, GXProjectionType type) {
  fhGXMatrixSetProjection(mtx, type);
}
void GXSetScissor(u32 left, u32 top, u32 wd, u32 ht) {}
void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) {
  fhGXTevSetAlphaIn(stage, a, b, c, d);
}
void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                     GXTevRegID out_reg) {
  (void)bias;
  (void)scale;
  (void)clamp;
  (void)out_reg;
  fhGXTevSetAlphaOp(stage, op);
}
void GXSetTevColor(GXTevRegID id, GXColor color) {}
void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) {
  fhGXTevSetColorIn(stage, a, b, c, d);
}
void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                     GXTevRegID out_reg) {
  (void)bias;
  (void)scale;
  (void)clamp;
  (void)out_reg;
  fhGXTevSetColorOp(stage, op);
}
void GXSetTevColorS10(GXTevRegID id, GXColorS10 color) {}
void GXSetTevDirect(GXTevStageID tev_stage) {}
void GXSetTevIndirect(GXTevStageID tev_stage, GXIndTexStageID ind_stage, GXIndTexFormat format,
                      GXIndTexBiasSel bias_sel, GXIndTexMtxID matrix_sel, GXIndTexWrap wrap_s, GXIndTexWrap wrap_t,
                      GXBool add_prev, GXBool ind_lod, GXIndTexAlphaSel alpha_sel) {}
void GXSetTevKAlphaSel(GXTevStageID stage, GXTevKAlphaSel sel) {}
void GXSetTevKColor(GXTevKColorID id, GXColor color) {}
void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel sel) {}
void GXSetTevOp(GXTevStageID id, GXTevMode mode) {}
void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID color) {
  fhGXTevSetOrder(stage, coord, map, color);
}
void GXSetTevSwapMode(GXTevStageID stage, GXTevSwapSel ras_sel, GXTevSwapSel tex_sel) {}
void GXSetTevSwapModeTable(GXTevSwapSel table, GXTevColorChan red, GXTevColorChan green, GXTevColorChan blue,
                           GXTevColorChan alpha) {}
void GXSetTexCoordGen2(GXTexCoordID dst_coord, GXTexGenType func, GXTexGenSrc src_param, u32 mtx, GXBool normalize,
                       u32 postmtx) {}
void GXSetTexCopyDst(u16 wd, u16 ht, GXTexFmt fmt, GXBool mipmap) {}
void GXSetTexCopySrc(u16 left, u16 top, u16 wd, u16 ht) {}
void GXSetViewport(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz) {
  (void)left;
  (void)top;
  (void)nearz;
  (void)farz;
  fhGXApplyViewport(left, top, wd, ht, nearz, farz);
}
void GXSetViewportJitter(f32 left, f32 top, f32 wd, f32 ht, f32 nearz, f32 farz, u32 field) {}
void GXSetVtxAttrFmt(GXVtxFmt vtxfmt, GXAttr attr, GXCompCnt cnt, GXCompType type, u8 frac) {
  fhGXSetVtxAttrFmt(vtxfmt, attr, cnt, type, frac);
}
void GXSetVtxDesc(GXAttr attr, GXAttrType type) {
  fhGXSetVtxDesc(attr, type);
}
void GXSetZCompLoc(GXBool before_tex) {}
void GXSetZMode(GXBool compare_enable, GXCompare func, GXBool update_enable) {
  fhGXApplyZMode(compare_enable, func, update_enable);
}
void GXTexCoord1x16(u16 index) {}
void GXTexCoord1x8(u8 index) {}
void GXTexCoord2f32(f32 s, f32 t) {
  fhGXCaptureTexCoord(s, t);
}
void GXTexCoord2s16(s16 s, s16 t) {}
void GXTexModeSync(void) {}

void GXGetLightAttnK(GXLightObj* light_, f32* k0, f32* k1, f32* k2) {
  (void)light_;
  if (k0 != 0) { *k0 = 0.0f; }
  if (k1 != 0) { *k1 = 0.0f; }
  if (k2 != 0) { *k2 = 0.0f; }
}

void GXSetTevIndRepeat(GXTevStageID tevStage) { (void)tevStage; }

GXRenderModeObj GXNtsc480IntDf = {
    VI_TVMODE_NTSC_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, 0, 0,
    {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6},
     {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}},
    {8, 8, 10, 12, 10, 8, 8}};
