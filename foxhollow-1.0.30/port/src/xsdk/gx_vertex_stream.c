#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

#include "xsdk_gx_capture.h"
#include "xsdk_gx_attributes.h"
#include "xsdk_gx_texture.h"
#include "xsdk_gx_pm4_demo.h"

void fhGXMatrixCurrentPair(float pos[12], float proj[16]);

static void fhStreamTransform(float position[4], const float posM[12], const float projM[16]) {
  float view[4];
  float clip[4];
  uint32_t i;
  view[0] = posM[0] * position[0] + posM[1] * position[1] + posM[2] * position[2] + posM[3] * position[3];
  view[1] = posM[4] * position[0] + posM[5] * position[1] + posM[6] * position[2] + posM[7] * position[3];
  view[2] = posM[8] * position[0] + posM[9] * position[1] + posM[10] * position[2] + posM[11] * position[3];
  view[3] = position[3];
  for (i = 0; i < 4; i++) {
    clip[i] = projM[i * 4 + 0] * view[0] + projM[i * 4 + 1] * view[1] + projM[i * 4 + 2] * view[2] +
              projM[i * 4 + 3] * view[3];
  }
  clip[2] = (clip[2] + clip[3]) * 0.5f;
  for (i = 0; i < 4; i++) {
    position[i] = clip[i];
  }
}

#define FH_GX_STREAM_MAX_VERTICES 65536
#define FH_GX_STREAM_STRIDE 32

static volatile uint32_t* sStream;
static u32 sStreamVertexCount;
static u32 sStreamCapacityVertices;

static int fhEnsureStream(u32 vertexCount) {
  volatile uint32_t* replacement;
  if (vertexCount == 0 || vertexCount > FH_GX_STREAM_MAX_VERTICES) {
    return 0;
  }
  if (sStream != NULL && sStreamCapacityVertices >= vertexCount) {
    return 1;
  }
  replacement = xsdk_gpu_alloc(vertexCount * FH_GX_STREAM_STRIDE);
  if (replacement == NULL) {
    return 0;
  }
  if (sStream != NULL) {
    xsdk_gpu_free(sStream);
  }
  sStream = replacement;
  sStreamCapacityVertices = vertexCount;
  return 1;
}

void fhGXVertexStreamReset(void) {
  sStreamVertexCount = 0;
}

u32 fhGXVertexStreamUpload(const void* vertices, u32 vertexCount) {
  u32 words;
  u32 i;

  if (vertices == NULL || vertexCount == 0 || vertexCount > FH_GX_STREAM_MAX_VERTICES) {
    return 0;
  }
  if (!fhEnsureStream(vertexCount)) {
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
  fhGXPM4DemoBind(0);
  xsdk_gpu_set_vertices(0, address, sStreamVertexCount * FH_GX_STREAM_STRIDE);
  xsdk_gpu_draw(primitiveType, vertexCount);
}

u32 fhGXVertexStreamUploadArrays(u32 vertexCount) {
  const void* positionArray = fhGXAttributesArray(GX_VA_POS);
  u8 positionStride = fhGXAttributesArrayStride(GX_VA_POS);
  u32 i;

  if (positionArray == NULL || positionStride == 0 || vertexCount == 0) {
    return 0;
  }
  if (!fhEnsureStream(vertexCount)) {
    return 0;
  }

  for (i = 0; i < vertexCount; i++) {
    const u8* p = (const u8*)positionArray + i * positionStride;
    float position[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    memcpy(&position, p, positionStride >= 12 ? 12 : positionStride);
    if (positionStride < 12) {
      s16 x = 0, y = 0, z = 0;
      memcpy(&x, p, 2);
      memcpy(&y, p + 2, 2);
      memcpy(&z, p + 4, 2);
      position[0] = x;
      position[1] = y;
      position[2] = z;
    }
    {
      float posM[12];
      float projM[16];
      fhGXMatrixCurrentPair(posM, projM);
      fhStreamTransform(position, posM, projM);
    }
    memcpy((void*)&sStream[i * 8], position, 16);
    memcpy((void*)&sStream[i * 8 + 4], color, 16);
  }

  __asm__ volatile("sync" ::: "memory");
  xsdk_gpu_invalidate(xsdk_gpu_address(sStream), vertexCount * FH_GX_STREAM_STRIDE);
  sStreamVertexCount = vertexCount;
  xsdk_log_write("gx_stream: array upload %u vertices", vertexCount);
  return xsdk_gpu_address(sStream);
}

u32 fhGXVertexStreamUploadCapture(void) {
  u32 count = fhGXCaptureVertexCount();
  u32 outputCount = count;
  u32 words;
  u32 i;

  if (fhGXCapturePrimitive() == GX_QUADS && count == 4) {
    outputCount = 6;
  }
  if (outputCount == 0) {
    return 0;
  }
  if (!fhEnsureStream(outputCount)) {
    xsdk_log_write("gx_stream: capture allocation failed");
    return 0;
  }

  words = outputCount * FH_GX_STREAM_STRIDE / 4;
  for (i = 0; i < outputCount; i++) {
    u32 source = i;
    float position[4];
    float color[4];
    float uv[2];
    uint32_t j;
    uint32_t base = i * 8;
    if (fhGXCapturePrimitive() == GX_QUADS) {
      static const u8 quadIndex[6] = { 0, 1, 2, 0, 2, 3 };
      source = quadIndex[i];
    }
    fhGXCaptureGetVertex(source, position, color, uv);
    {
      float posM[12];
      float projM[16];
      fhGXMatrixCurrentPair(posM, projM);
      fhStreamTransform(position, posM, projM);
    }
    for (j = 0; j < 4; j++) {
      memcpy((void*)&sStream[base + j], &position[j], 4);
    }
    (void)uv;
    for (j = 0; j < 4; j++) {
      memcpy((void*)&sStream[base + 4 + j], &color[j], 4);
    }
  }
  __asm__ volatile("sync" ::: "memory");
  xsdk_gpu_invalidate(xsdk_gpu_address(sStream), words * 4);
  sStreamVertexCount = outputCount;
  {
    static u32 sV0Count;
    float v0[4];
    sV0Count++;
    if (sV0Count <= 12) {
      memcpy(v0, (const void*)&sStream[0], sizeof(v0));
      xsdk_log_write("gx_stream: captured %u vertices v0clip %.3f %.3f %.3f %.3f", outputCount, (double)v0[0],
                     (double)v0[1], (double)v0[2], (double)v0[3]);
    } else {
      xsdk_log_write("gx_stream: captured %u vertices", outputCount);
    }
  }
  return xsdk_gpu_address(sStream);
}

void fhGXVertexStreamClose(void) {
  if (sStream != NULL) {
    xsdk_gpu_free(sStream);
    sStream = NULL;
  }
  sStreamVertexCount = 0;
}
