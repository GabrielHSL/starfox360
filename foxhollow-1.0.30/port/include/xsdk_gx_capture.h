#ifndef XSDK_GX_CAPTURE_H
#define XSDK_GX_CAPTURE_H

#include <dolphin/gx.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXCaptureBegin(GXPrimitive primitive, GXVtxFmt vtxfmt, u16 nverts);
void fhGXCapturePosition(f32 x, f32 y, f32 z);
void fhGXCaptureColor(u8 r, u8 g, u8 b, u8 a);
void fhGXCaptureTexCoord(f32 s, f32 t);
void fhGXCaptureNormal(f32 x, f32 y, f32 z);
void fhGXCaptureVertex(void);
void fhGXCaptureEnd(void);
void fhGXCaptureStats(void);
u32 fhGXCaptureVertexCount(void);
u32 fhGXCaptureVtxFmt(void);
u32 fhGXCapturePrimitive(void);
const void* fhGXCaptureVertexData(void);
void fhGXCaptureGetVertex(u32 index, float position[4], float color[4], float uv[2]);

#ifdef __cplusplus
}
#endif

#endif
