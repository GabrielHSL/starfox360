#ifndef XSDK_GX_VERTEX_STREAM_H
#define XSDK_GX_VERTEX_STREAM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXVertexStreamReset(void);
u32 fhGXVertexStreamUpload(const void* vertices, u32 vertexCount);
void fhGXVertexStreamSet(u32 primitiveType, u32 vertexCount);
void fhGXVertexStreamClose(void);
u32 fhGXVertexStreamUploadCapture(void);
u32 fhGXVertexStreamUploadArrays(u32 vertexCount);

#ifdef __cplusplus
}
#endif

#endif
