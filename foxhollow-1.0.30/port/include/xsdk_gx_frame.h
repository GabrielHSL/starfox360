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

#ifdef __cplusplus
}
#endif

#endif
