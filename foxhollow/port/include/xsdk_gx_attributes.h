#ifndef XSDK_GX_ATTRIBUTES_H
#define XSDK_GX_ATTRIBUTES_H

#include <dolphin/gx.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXAttributesInit(void);
void fhGXSetVtxDesc(GXAttr attr, GXAttrType type);
void fhGXSetVtxAttrFmt(GXVtxFmt vtxfmt, GXAttr attr, GXCompCnt count, GXCompType type, u8 frac);
void fhGXSetArray(GXAttr attr, const void* data, u32 size, u8 stride, bool littleEndian);
void fhGXAttributesStats(GXVtxFmt vtxfmt);
const void* fhGXAttributesArray(GXAttr attr);
u32 fhGXAttributesArraySize(GXAttr attr);
u8 fhGXAttributesArrayStride(GXAttr attr);

#ifdef __cplusplus
}
#endif

#endif
