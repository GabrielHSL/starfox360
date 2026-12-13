#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/texture.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

#define FH_GX_TEXTURE_SLOTS 64

typedef struct {
  GXTexObj* obj;
  XsdkTexture texture;
  XsdkSamplerState sampler;
  int initialized;
} FhGXTexture;

static FhGXTexture sTextures[FH_GX_TEXTURE_SLOTS];
static int sTextureActive;

static uint32_t fh_format(GXTexFmt format) {
  switch (format) {
  case GX_TF_I4:
  case GX_TF_I8:
  case GX_TF_IA4:
  case GX_TF_IA8:
  case GX_CTF_A8:
  case GX_CTF_R8:
  case GX_CTF_G8:
  case GX_CTF_B8:
    return XSDK_FORMAT_R8;
  case GX_TF_RGB565:
    return XSDK_FORMAT_R5G6B5;
  case GX_TF_RGBA8:
  case GX_TF_RGB5A3:
  case GX_TF_CMPR:
  default:
    return XSDK_FORMAT_A8R8G8B8;
  }
}

static uint32_t fh_address(GXTexWrapMode mode) {
  switch (mode) {
  case GX_CLAMP:
    return XSDK_ADDRESS_CLAMP;
  case GX_MIRROR:
    return XSDK_ADDRESS_MIRROR;
  default:
    return XSDK_ADDRESS_WRAP;
  }
}

void fhGXTextureInit(void) {
  memset(sTextures, 0, sizeof(sTextures));
  sTextureActive = 0;
}

static void fh_cmpr_decode(const u8* src, u32 width, u32 height, u32* dst) {
  u32 by;
  u32 bx;
  for (by = 0; by < height; by += 4) {
    for (bx = 0; bx < width; bx += 4) {
      const u32 blockIndex = (by / 4) * ((width + 3) / 4) + (bx / 4);
      const u8* block = src + blockIndex * 8;
      u16 c0 = ((u16)block[0] << 8) | block[1];
      u16 c1 = ((u16)block[2] << 8) | block[3];
      u32 bits = ((u32)block[4] << 24) | ((u32)block[5] << 16) | ((u32)block[6] << 8) | block[7];
      u32 colors[4];
      colors[0] = 0xff000000u | (((c0 & 0xf800) >> 8) << 16) | (((c0 & 0x07e0) >> 3) << 8) | ((c0 & 0x001f) << 3);
      colors[1] = 0xff000000u | (((c1 & 0xf800) >> 8) << 16) | (((c1 & 0x07e0) >> 3) << 8) | ((c1 & 0x001f) << 3);
      if (c0 > c1) {
        colors[2] = 0xff000000u | (((((c0 & 0xf800) >> 11) * 2 + ((c1 & 0xf800) >> 11)) / 3) << 16);
        colors[2] |= (((((c0 & 0x07e0) >> 5) * 2 + ((c1 & 0x07e0) >> 5)) / 3) << 8);
        colors[2] |= (((((c0 & 0x001f) * 2 + (c1 & 0x001f)) / 3) << 0));
        colors[3] = 0xff000000u | (((((c0 & 0xf800) >> 11) + ((c1 & 0xf800) >> 11) * 2) / 3) << 16);
        colors[3] |= (((((c0 & 0x07e0) >> 5) + ((c1 & 0x07e0) >> 5) * 2) / 3) << 8);
        colors[3] |= ((((c0 & 0x001f) + (c1 & 0x001f) * 2) / 3) << 0);
      } else {
        colors[2] = 0xff000000u | (((((c0 & 0xf800) >> 11) + ((c1 & 0xf800) >> 11)) / 2) << 16);
        colors[2] |= (((((c0 & 0x07e0) >> 5) + ((c1 & 0x07e0) >> 5)) / 2) << 8);
        colors[2] |= ((((c0 & 0x001f) + (c1 & 0x001f)) / 2) << 0);
        colors[3] = 0;
      }
      for (u32 y = 0; y < 4 && by + y < height; y++) {
        for (u32 x = 0; x < 4 && bx + x < width; x++) {
          u32 code = (bits >> (30 - 2 * (y * 4 + x))) & 3u;
          dst[(by + y) * width + bx + x] = colors[code];
        }
      }
    }
  }
}

static u32* fh_convert_rgba8(const u8* src, u32 width, u32 height) {
  u32* dst = (u32*)malloc(width * height * 4);
  if (dst == NULL) return NULL;
  for (u32 y = 0; y < height; y++) {
    for (u32 x = 0; x < width; x++) {
      u32 tile = (y & ~3u) * width + (x & ~3u) * 4 + (y & 3u) * 4 + (x & 3u);
      u32 ar = ((u32)src[tile * 2] << 8) | src[tile * 2 + 1];
      u32 gb = ((u32)src[tile * 2 + width * height * 2] << 8) | src[tile * 2 + width * height * 2 + 1];
      u32 r = ar >> 8;
      u32 a = ar & 0xff;
      u32 g = gb >> 8;
      u32 b = gb & 0xff;
      dst[y * width + x] = a << 24 | r << 16 | g << 8 | b;
    }
  }
  return dst;
}

static u16* fh_convert_rgb565(const u8* src, u32 width, u32 height) {
  u16* dst = (u16*)malloc(width * height * 2);
  if (dst == NULL) return NULL;
  memcpy(dst, src, width * height * 2);
  return dst;
}

static u32* fh_convert_rgb5a3(const u8* src, u32 width, u32 height) {
  u32* dst = (u32*)malloc(width * height * 4);
  if (dst == NULL) return NULL;
  for (u32 i = 0; i < width * height; i++) {
    u16 v = ((u16)src[i * 2] << 8) | src[i * 2 + 1];
    u32 r, g, b, a;
    if (v & 0x8000) {
      r = ((v >> 10) & 31) * 255 / 31;
      g = ((v >> 5) & 31) * 255 / 31;
      b = (v & 31) * 255 / 31;
      a = 255;
    } else {
      r = ((v >> 8) & 15) * 255 / 15;
      g = ((v >> 4) & 15) * 255 / 15;
      b = (v & 15) * 255 / 15;
      a = ((v >> 12) & 7) * 255 / 7;
    }
    dst[i] = a << 24 | r << 16 | g << 8 | b;
  }
  return dst;
}

static u32* fh_convert_i(const u8* src, u32 width, u32 height, GXTexFmt format) {
  u32* dst = (u32*)malloc(width * height * 4);
  if (dst == NULL) return NULL;
  for (u32 i = 0; i < width * height; i++) {
    u32 v;
    u32 a;
    if (format == GX_TF_I4) {
      u8 packed = src[i / 2];
      v = (i & 1) ? (packed & 15) : (packed >> 4);
      v = v * 255 / 15;
      a = 255;
    } else if (format == GX_TF_IA4) {
      u8 packed = src[i];
      v = (packed & 15) * 255 / 15;
      a = (packed >> 4) * 255 / 15;
    } else if (format == GX_TF_IA8) {
      u8 a8 = src[i * 2];
      u8 i8 = src[i * 2 + 1];
      v = i8;
      a = a8;
    } else {
      v = src[i];
      a = 255;
    }
    dst[i] = a << 24 | v << 16 | v << 8 | v;
  }
  return dst;
}

void fhGXTextureCreate(GXTexObj* obj, const void* data, u16 width, u16 height,
                       GXTexFmt format, GXTexWrapMode wrapS, GXTexWrapMode wrapT) {
  u32 index;
  XsdkSampler sampler;
  u32 xsdkFormat;
  u32 rowBytes;

  if (obj != NULL) {
    obj->dummy[1] = (uint32_t)format;
    obj->dummy[2] = (uint32_t)width | ((uint32_t)height << 16);
  }
  if (obj == NULL || data == NULL || width == 0 || height == 0) {
    return;
  }

  index = FH_GX_TEXTURE_SLOTS;
  for (u32 i = 0; i < FH_GX_TEXTURE_SLOTS; i++) {
    if (sTextures[i].initialized && sTextures[i].obj == obj) {
      index = i;
      break;
    }
  }
  xsdkFormat = fh_format(format);
  if (index >= FH_GX_TEXTURE_SLOTS) {
    index = 0;
    for (; index < FH_GX_TEXTURE_SLOTS && sTextures[index].initialized; index++) {}
    if (index >= FH_GX_TEXTURE_SLOTS) {
      index = 0;
    }
    if (sTextures[index].initialized) {
      xsdk_texture_free(&sTextures[index].texture);
      sTextures[index].initialized = 0;
    }
    if (!NT_SUCCESS(xsdk_texture_create(&sTextures[index].texture, xsdkFormat, width, height, 1, false))) {
      xsdk_log_write("gx_texture: texture create failed slot=%u", index);
      return;
    }
  }

  rowBytes = width * 4;
  if (xsdkFormat == XSDK_FORMAT_R5G6B5 || xsdkFormat == XSDK_FORMAT_A4R4G4B4) {
    rowBytes = width * 2;
  } else if (xsdkFormat == XSDK_FORMAT_R8) {
    rowBytes = width;
  }

  if (format == GX_TF_CMPR) {
    u32* decoded = (u32*)malloc((size_t)width * height * 4);
    if (decoded != NULL) {
      fh_cmpr_decode((const u8*)data, width, height, decoded);
      xsdk_texture_upload(&sTextures[index].texture, 0, decoded, width * 4);
      free(decoded);
    }
  } else if (format == GX_TF_RGBA8) {
    u32* converted = fh_convert_rgba8((const u8*)data, width, height);
    if (converted != NULL) {
      xsdk_texture_upload(&sTextures[index].texture, 0, converted, width * 4);
      free(converted);
    }
  } else if (format == GX_TF_RGB5A3) {
    u32* converted = fh_convert_rgb5a3((const u8*)data, width, height);
    if (converted != NULL) {
      xsdk_texture_upload(&sTextures[index].texture, 0, converted, width * 4);
      free(converted);
    }
  } else if (format == GX_TF_I4 || format == GX_TF_I8 || format == GX_TF_IA4 || format == GX_TF_IA8) {
    u32* converted = fh_convert_i((const u8*)data, width, height, format);
    if (converted != NULL) {
      xsdk_texture_upload(&sTextures[index].texture, 0, converted, width * 4);
      free(converted);
    }
  } else {
    xsdk_texture_upload(&sTextures[index].texture, 0, data, rowBytes);
  }

  memset(&sampler, 0, sizeof(sampler));
  sampler.mag_filter = XSDK_FILTER_LINEAR;
  sampler.min_filter = XSDK_FILTER_LINEAR;
  sampler.mip_filter = XSDK_FILTER_LINEAR;
  sampler.address_u = fh_address(wrapS);
  sampler.address_v = fh_address(wrapT);
  sampler.address_w = XSDK_ADDRESS_CLAMP;
  sampler.level_count = 1;
  xsdk_texture_sampler_state(&sTextures[index].sampler, &sampler);

  sTextures[index].obj = obj;
  sTextures[index].initialized = 1;
  xsdk_log_write("gx_texture: slot=%u format=%u %ux%u", index, xsdkFormat, width, height);
}

void fhGXTextureLoad(GXTexObj* obj, GXTexMapID id) {
  u32 slot = (u32)id;
  if (slot >= FH_GX_TEXTURE_SLOTS) {
    return;
  }
  if (!sTextures[slot].initialized) {
    for (u32 i = 0; i < FH_GX_TEXTURE_SLOTS; i++) {
      if (sTextures[i].initialized && sTextures[i].obj == obj) {
        slot = i;
        break;
      }
    }
  }
  if (slot < FH_GX_TEXTURE_SLOTS && sTextures[slot].initialized) {
    sTextureActive = 1;
    xsdk_gpu_set_texture(slot, &sTextures[slot].texture, &sTextures[slot].sampler);
  }
}

int fhGXTextureActive(void) {
  return sTextureActive;
}

void fhGXTextureClose(void) {
  for (u32 i = 0; i < FH_GX_TEXTURE_SLOTS; i++) {
    if (sTextures[i].initialized) {
      xsdk_texture_free(&sTextures[i].texture);
      sTextures[i].initialized = 0;
    }
  }
}
