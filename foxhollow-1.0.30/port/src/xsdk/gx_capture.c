#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/log.h>

#define FH_GX_CAPTURE_VERTICES 65536

typedef struct {
  float x;
  float y;
  float z;
  float s;
  float t;
  u8 r;
  u8 g;
  u8 b;
  u8 a;
} FhGXVertex;

static FhGXVertex sVertices[FH_GX_CAPTURE_VERTICES];
static u32 sVertexCount;
static u32 sPrimitiveCount;
static GXPrimitive sPrimitive;
static GXVtxFmt sVtxFmt;
static u32 sNVerts;
static FhGXVertex sCurrent;
static int sHasPosition;

void fhGXCaptureBegin(GXPrimitive primitive, GXVtxFmt vtxfmt, u16 nverts) {
  sPrimitive = primitive;
  sVtxFmt = vtxfmt;
  sNVerts = nverts;
  sHasPosition = 0;
}

void fhGXCapturePosition(f32 x, f32 y, f32 z) {
  sCurrent.x = x;
  sCurrent.y = y;
  sCurrent.z = z;
  sHasPosition = 1;
}

void fhGXCaptureColor(u8 r, u8 g, u8 b, u8 a) {
  sCurrent.r = r;
  sCurrent.g = g;
  sCurrent.b = b;
  sCurrent.a = a;
}

void fhGXCaptureTexCoord(f32 s, f32 t) {
  sCurrent.s = s;
  sCurrent.t = t;
}

void fhGXCaptureNormal(f32 x, f32 y, f32 z) {
  (void)x;
  (void)y;
  (void)z;
}

void fhGXCaptureVertex(void) {
  if (!sHasPosition || sVertexCount >= FH_GX_CAPTURE_VERTICES) {
    return;
  }
  sVertices[sVertexCount++] = sCurrent;
  sHasPosition = 0;
}

void fhGXCaptureEnd(void) {
  if (sNVerts == 0) {
    sNVerts = sVertexCount;
  }
  sPrimitiveCount++;
}

void fhGXCaptureStats(void) {
  xsdk_log_write("gx_capture: vertices=%u primitives=%u primitive=%u fmt=%u nverts=%u",
                 sVertexCount, sPrimitiveCount, (unsigned)sPrimitive,
                 (unsigned)sVtxFmt, sNVerts);
}

u32 fhGXCaptureVertexCount(void) {
  return sVertexCount;
}

u32 fhGXCaptureVtxFmt(void) {
  return (u32)sVtxFmt;
}
