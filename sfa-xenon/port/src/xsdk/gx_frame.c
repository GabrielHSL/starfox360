#include <stdint.h>
#include <stdio.h>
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

  (void)width;
  (void)height;
  xsdk_gpu_resolve(sFrameAddress, 1280, 720, sClearARGB != 0 ? sClearARGB : 0xFF000000u);
  xsdk_gpu_invalidate(sFrameAddress, 1280u * 720u * 4u);
  pixels = xsdk_present_pixels(sFrameAddress);
  if (sFrameCount == 120 && pixels != NULL) {
    FILE* capture = fopen("game:\\frame600.ppm", "wb");
    if (capture != NULL) {
      uint32_t i;
      uint32_t total = 1280u * 720u;
      fprintf(capture, "P6\n1280 720\n255\n");
      for (i = 0; i < total; i++) {
        uint32_t pixel = pixels[i];
        unsigned char rgb[3];
        rgb[0] = (unsigned char)(pixel >> 16);
        rgb[1] = (unsigned char)(pixel >> 8);
        rgb[2] = (unsigned char)pixel;
        fwrite(rgb, 1, 3, capture);
      }
      fclose(capture);
      xsdk_log_write("gx: frame capture game:\\frame600.ppm clear=0x%08X", (unsigned)sClearARGB);
    }
  }
  xsdk_present_end();
  sFrameBegun = 0;
  sFrameCount++;
}

void fhGXFrameStats(void) {
  XsdkPresentStats present;
  xsdk_present_stats(&present);
  if (sFrameCount > 12 && (sFrameCount % 600u) != 0) {
    return;
  }
  xsdk_log_write("gx: frame=%u present flips=%u missed=%u late=%u", sFrameCount,
                 present.flips, present.missed, present.late);
}
