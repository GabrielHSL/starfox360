#ifndef XSDK_GX_FRAME_H
#define XSDK_GX_FRAME_H

#include <dolphin/gx.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXFrameSetSize(uint32_t width, uint32_t height);
void fhGXFrameSetClear(GXColor clear, u32 z);
int fhGXFrameBegin(void);
void fhGXFrameClearPresent(void);
void fhGXFrameStats(void);
void fhGXApplyViewport(f32 left, f32 top, f32 width, f32 height, f32 nearz, f32 farz);
void fhGXApplyCull(GXCullMode mode);
void fhGXApplyZMode(GXBool compare, GXCompare func, GXBool update);
void fhGXApplyBlend(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op);

#ifdef __cplusplus
}
#endif

#endif
