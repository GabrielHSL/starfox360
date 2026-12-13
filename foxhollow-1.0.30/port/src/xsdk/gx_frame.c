#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <dolphin/vi.h>
#include <xsdk/gpu.h>
#include <xsdk/present.h>
#include <xsdk/log.h>

#include "xsdk_gx_pm4_demo.h"

static uint32_t sFrameWidth;
static uint32_t sFrameHeight;
static uint32_t sClearARGB;
static uint32_t sFrameAddress;
static int sFrameBegun;
static int sFrameCount;

void fhGXFrameSetSize(uint32_t width, uint32_t height) {
  sFrameWidth = width;
  sFrameHeight = height;
}

void fhGXFrameSetClear(GXColor clear, u32 z) {
  (void)z;
  sClearARGB = 0xff000000u |
               ((uint32_t)clear.r << 16) |
               ((uint32_t)clear.g << 8) |
               (uint32_t)clear.b;
}

int fhGXFrameBegin(void) {
  if (sFrameBegun) {
    return 1;
  }
  if (!NT_SUCCESS(xsdk_present_begin(&sFrameAddress, 16))) {
    return 0;
  }
  sFrameBegun = 1;
  return 1;
}

void fhGXFrameClearPresent(void) {
  volatile uint32_t* pixels;
  uint32_t width;
  uint32_t height;

  if (!fhGXFrameBegin()) {
    xsdk_log_write("gx: present_begin unavailable");
    return;
  }

  width = sFrameWidth;
  height = sFrameHeight;
  if (width == 0 || height == 0) {
    width = 1280;
    height = 720;
  }

  pixels = xsdk_present_pixels(sFrameAddress);
  (void)pixels;

  xsdk_gpu_set_target(width, height);
  fhGXPM4DemoDraw(sFrameAddress);
  xsdk_present_end();
  sFrameBegun = 0;
  sFrameCount++;
}

void fhGXFrameStats(void) {
  XsdkPresentStats present;
  xsdk_present_stats(&present);
  xsdk_log_write("gx: frame=%u present flips=%u missed=%u late=%u", sFrameCount,
                 present.flips, present.missed, present.late);
}
