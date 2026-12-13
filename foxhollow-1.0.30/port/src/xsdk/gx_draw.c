#include <stdint.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

static u32 sPrimitiveType;
static u32 sVertexCount;
static u32 sDrawCount;

u32 fhGXDrawPrimitive(GXPrimitive primitive) {
  switch (primitive) {
  case GX_POINTS:
    sPrimitiveType = XSDK_PRIMITIVE_POINT_LIST;
    break;
  case GX_LINES:
  case GX_LINESTRIP:
    sPrimitiveType = primitive == GX_LINESTRIP ? XSDK_PRIMITIVE_LINE_STRIP : XSDK_PRIMITIVE_LINE_LIST;
    break;
  case GX_TRIANGLEFAN:
    sPrimitiveType = XSDK_PRIMITIVE_TRIANGLE_FAN;
    break;
  case GX_TRIANGLESTRIP:
    sPrimitiveType = XSDK_PRIMITIVE_TRIANGLE_STRIP;
    break;
  case GX_TRIANGLES:
  case GX_QUADS:
  default:
    sPrimitiveType = XSDK_PRIMITIVE_TRIANGLE_LIST;
    break;
  }
  return sPrimitiveType;
}

void fhGXDrawBegin(GXPrimitive primitive, u16 nverts) {
  sPrimitiveType = fhGXDrawPrimitive(primitive);
  sVertexCount = primitive == GX_QUADS ? (u32)nverts / 4u * 6u : (u32)nverts;
}

void fhGXDrawSubmit(void) {
  sDrawCount++;
  xsdk_log_write("gx_draw: primitive=%u vertices=%u draws=%u",
                 sPrimitiveType, sVertexCount, sDrawCount);
}

u32 fhGXDrawVertexCount(void) {
  return sVertexCount;
}
