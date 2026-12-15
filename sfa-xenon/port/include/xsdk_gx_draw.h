#ifndef XSDK_GX_DRAW_H
#define XSDK_GX_DRAW_H

#include <dolphin/gx.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

u32 fhGXDrawPrimitive(GXPrimitive primitive);
void fhGXDrawBegin(GXPrimitive primitive, u16 nverts);
void fhGXDrawSubmit(void);
u32 fhGXDrawVertexCount(void);

#ifdef __cplusplus
}
#endif

#endif
