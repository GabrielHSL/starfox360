#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/log.h>

#include "xsdk_gx_capture.h"

#define FH_GX_VTX_FORMATS 8
#define FH_GX_VA_COUNT 13

static GXAttrType sVtxDesc[FH_GX_VA_COUNT];
static struct {
  GXCompCnt count;
  GXCompType type;
  u8 frac;
} sVtxFmt[FH_GX_VTX_FORMATS][FH_GX_VA_COUNT];

static const void* sArrays[FH_GX_VA_COUNT];
static u32 sArraySizes[FH_GX_VA_COUNT];
static u8 sArrayStrides[FH_GX_VA_COUNT];
static bool sArrayLittleEndian[FH_GX_VA_COUNT];
static u32 sAttributeChanges;

void fhGXAttributesInit(void) {
  memset(sVtxDesc, 0, sizeof(sVtxDesc));
  memset(sVtxFmt, 0, sizeof(sVtxFmt));
  memset(sArrays, 0, sizeof(sArrays));
  memset(sArraySizes, 0, sizeof(sArraySizes));
  memset(sArrayStrides, 0, sizeof(sArrayStrides));
  memset(sArrayLittleEndian, 0, sizeof(sArrayLittleEndian));
  sAttributeChanges = 0;
}

void fhGXSetVtxDesc(GXAttr attr, GXAttrType type) {
  if ((u32)attr < FH_GX_VA_COUNT) {
    sVtxDesc[(u32)attr] = type;
    sAttributeChanges++;
  }
}

void fhGXSetVtxAttrFmt(GXVtxFmt vtxfmt, GXAttr attr, GXCompCnt count, GXCompType type, u8 frac) {
  if ((u32)vtxfmt < FH_GX_VTX_FORMATS && (u32)attr < FH_GX_VA_COUNT) {
    sVtxFmt[(u32)vtxfmt][(u32)attr].count = count;
    sVtxFmt[(u32)vtxfmt][(u32)attr].type = type;
    sVtxFmt[(u32)vtxfmt][(u32)attr].frac = frac;
    sAttributeChanges++;
  }
}

void fhGXSetArray(GXAttr attr, const void* data, u32 size, u8 stride, bool littleEndian) {
  if ((u32)attr < FH_GX_VA_COUNT) {
    sArrays[(u32)attr] = data;
    sArraySizes[(u32)attr] = size;
    sArrayStrides[(u32)attr] = stride;
    sArrayLittleEndian[(u32)attr] = littleEndian;
  }
}

const void* fhGXAttributesArray(GXAttr attr) {
  return (u32)attr < FH_GX_VA_COUNT ? sArrays[(u32)attr] : NULL;
}

u32 fhGXAttributesArraySize(GXAttr attr) {
  return (u32)attr < FH_GX_VA_COUNT ? sArraySizes[(u32)attr] : 0;
}

u8 fhGXAttributesArrayStride(GXAttr attr) {
  return (u32)attr < FH_GX_VA_COUNT ? sArrayStrides[(u32)attr] : 0;
}

void fhGXAttributesStats(GXVtxFmt vtxfmt) {
  u32 direct = 0;
  u32 indexed = 0;
  u32 i;
  for (i = 0; i < FH_GX_VA_COUNT; i++) {
    if (sVtxDesc[i] == GX_DIRECT) {
      direct++;
    } else if (sVtxDesc[i] == GX_INDEX8 || sVtxDesc[i] == GX_INDEX16) {
      indexed++;
    }
  }
  {
    static u32 sLogCount;
    sLogCount++;
    if (sLogCount > 12 && (sLogCount % 600u) != 0) {
      return;
    }
  }
  xsdk_log_write("gx_attributes: fmt=%u changes=%u direct=%u indexed=%u vertices=%u",
                 (unsigned)vtxfmt, sAttributeChanges, direct, indexed,
                 fhGXCaptureVertexCount());
}
