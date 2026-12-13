#ifndef XSDK_GX_TEXTURE_H
#define XSDK_GX_TEXTURE_H

#include <dolphin/gx.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXTextureInit(void);
void fhGXTextureCreate(GXTexObj* obj, const void* data, u16 width, u16 height,
                       GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT);
void fhGXTextureLoad(GXTexObj* obj, GXTexMapID id);
void fhGXTextureClose(void);
int fhGXTextureActive(void);

#ifdef __cplusplus
}
#endif

#endif
