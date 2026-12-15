#ifndef XSDK_GX_MATRIX_H
#define XSDK_GX_MATRIX_H

#include <dolphin/gx.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXMatrixInit(void);
void fhGXMatrixLoadPosition(const void* matrix, u32 id);
void fhGXMatrixLoadNormal(const void* matrix, u32 id);
void fhGXMatrixSetCurrent(u32 id);
void fhGXMatrixSetProjection(const void* matrix, GXProjectionType type);
void fhGXMatrixApplyConstants(void);
u32 fhGXMatrixCurrent(void);

#ifdef __cplusplus
}
#endif

#endif
