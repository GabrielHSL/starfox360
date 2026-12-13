#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

#include "xsdk_gx_capture.h"

#define FH_GX_STREAM_MAX_VERTICES 65536
#define FH_GX_STREAM_STRIDE 32

static volatile uint32_t* sStream;
static u32 sStreamVertexCount;

void fhGXVertexStreamReset(void) {
  sStreamVertexCount = 0;
}

u32 fhGXVertexStreamUpload(const void* vertices, u32 vertexCount) {
  u32 words;
  u32 i;

  if (vertices == NULL || vertexCount == 0 || vertexCount > FH_GX_STREAM_MAX_VERTICES) {
    return 0;
  }
  if (sStream == NULL) {
    sStream = xsdk_gpu_alloc(vertexCount * FH_GX_STREAM_STRIDE);
  }
  if (sStream == NULL) {
    xsdk_log_write("gx_stream: allocation failed");
    return 0;
  }

  words = vertexCount * FH_GX_STREAM_STRIDE / 4;
  memcpy((void*)sStream, vertices, words * 4);
  __asm__ volatile("sync" ::: "memory");
  xsdk_gpu_invalidate(xsdk_gpu_address(sStream), words * 4);
  sStreamVertexCount = vertexCount;
  xsdk_log_write("gx_stream: uploaded %u vertices, %u bytes", vertexCount, words * 4);
  return xsdk_gpu_address(sStream);
}

void fhGXVertexStreamSet(u32 primitiveType, u32 vertexCount) {
  u32 address;
  if (sStream == NULL || sStreamVertexCount == 0) {
    return;
  }
  address = xsdk_gpu_address(sStream);
  xsdk_gpu_set_vertices(0, address, sStreamVertexCount * FH_GX_STREAM_STRIDE);
  xsdk_gpu_draw(primitiveType, vertexCount);
}

void fhGXVertexStreamClose(void) {
  if (sStream != NULL) {
    xsdk_gpu_free(sStream);
    sStream = NULL;
  }
  sStreamVertexCount = 0;
}
