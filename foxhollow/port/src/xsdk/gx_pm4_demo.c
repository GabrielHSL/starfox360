#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/present.h>
#include <xsdk/log.h>
#include <xsdk/shader.h>

#include "xsdk_gx_frame.h"

#include "triangle_vertex_shader.inc"
#include "triangle_pixel_shader.inc"
#include "texture_vertex_shader.inc"
#include "texture_pixel_shader.inc"
#include "xsdk_gx_texture.h"

#define FH_PM4_WIDTH 1280
#define FH_PM4_HEIGHT 720
#define FH_PM4_STRIDE 32
#define FH_PM4_COLOR_OFFSET 16

static XsdkShader sVertex;
static XsdkShader sPixel;
static XsdkShader sTextureVertex;
static XsdkShader sTexturePixel;
static volatile uint32_t* sVertices;
static int sLoaded;

static const XsdkVertexElement sTextureLayout[] = {
  { .usage = XSDK_USAGE_POSITION, .usage_index = 0, .format = XSDK_VERTEX_FLOAT4, .stream = 0, .offset_bytes = 0,
    .components = { XSDK_COMPONENT_X, XSDK_COMPONENT_Y, XSDK_COMPONENT_Z, XSDK_COMPONENT_W }, .per_instance = false },
  { .usage = XSDK_USAGE_TEXCOORD, .usage_index = 0, .format = XSDK_VERTEX_FLOAT2, .stream = 0,
    .offset_bytes = 16,
    .components = { XSDK_COMPONENT_X, XSDK_COMPONENT_Y, XSDK_COMPONENT_Z, XSDK_COMPONENT_W }, .per_instance = false },
};

static const XsdkVertexElement sLayout[] = {
  { .usage = XSDK_USAGE_POSITION, .usage_index = 0, .format = XSDK_VERTEX_FLOAT4, .stream = 0, .offset_bytes = 0,
    .components = { XSDK_COMPONENT_X, XSDK_COMPONENT_Y, XSDK_COMPONENT_Z, XSDK_COMPONENT_W }, .per_instance = false },
  { .usage = XSDK_USAGE_COLOR, .usage_index = 0, .format = XSDK_VERTEX_FLOAT4, .stream = 0,
    .offset_bytes = FH_PM4_COLOR_OFFSET,
    .components = { XSDK_COMPONENT_X, XSDK_COMPONENT_Y, XSDK_COMPONENT_Z, XSDK_COMPONENT_W }, .per_instance = false },
};

static const float sTriangle[3][8] = {
  { 0.0f, 0.75f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f },
  { -0.75f, -0.75f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f },
  { 0.75f, -0.75f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f },
};

int fhGXPM4DemoInit(void) {
  uint32_t strides[] = { FH_PM4_STRIDE };
  uint32_t i;
  uint32_t words;

  memset(&sVertex, 0, sizeof(sVertex));
  memset(&sPixel, 0, sizeof(sPixel));
  memset(&sTextureVertex, 0, sizeof(sTextureVertex));
  memset(&sTexturePixel, 0, sizeof(sTexturePixel));

  if (!NT_SUCCESS(xsdk_shader_load(&sVertex, triangle_vertex_shader, sizeof(triangle_vertex_shader))) ||
      !NT_SUCCESS(xsdk_shader_load(&sPixel, triangle_pixel_shader, sizeof(triangle_pixel_shader))) ||
      !NT_SUCCESS(xsdk_shader_set_vertex_layout(&sVertex, sLayout, 2, strides))) {
    xsdk_log_write("gx_pm4: shader/layout load failed");
    return 0;
  }

  if (!NT_SUCCESS(xsdk_shader_load(&sTextureVertex, texture_vertex_shader, sizeof(texture_vertex_shader))) ||
      !NT_SUCCESS(xsdk_shader_load(&sTexturePixel, texture_pixel_shader, sizeof(texture_pixel_shader)))) {
    xsdk_log_write("gx_pm4: texture shaders load failed");
  }

  sVertices = xsdk_gpu_alloc(sizeof(sTriangle));
  if (sVertices == NULL) {
    xsdk_log_write("gx_pm4: vertex allocation failed");
    return 0;
  }

  words = sizeof(sTriangle) / sizeof(uint32_t);
  for (i = 0; i < words; i++) {
    uint32_t word;
    memcpy(&word, ((const uint8_t*)sTriangle) + i * 4, 4);
    sVertices[i] = word;
  }
  __asm__ volatile("sync" ::: "memory");
  xsdk_gpu_invalidate(xsdk_gpu_address(sVertices), sizeof(sTriangle));
  sLoaded = 1;
  xsdk_log_write("gx_pm4: demo triangle shaders/layout/buffer ready");
  return 1;
}

void fhGXPM4DemoSetTextureMode(int textureMode) {
  uint32_t strides[] = { textureMode ? 32u : FH_PM4_STRIDE };
  if (textureMode) {
    (void)xsdk_shader_set_vertex_layout(&sTextureVertex, sTextureLayout, 2, strides);
  } else {
    (void)xsdk_shader_set_vertex_layout(&sVertex, sLayout, 2, strides);
  }
}

void fhGXPM4DemoBind(int textureMode) {
  if (!sLoaded) {
    return;
  }
  if (textureMode) {
    fhGXPM4DemoSetTextureMode(1);
    xsdk_gpu_set_shaders(&sTextureVertex, &sTexturePixel);
  } else {
    fhGXPM4DemoSetTextureMode(0);
    xsdk_gpu_set_shaders(&sVertex, &sPixel);
  }
}

void fhGXPM4DemoDraw(uint32_t address) {
  if (!sLoaded) {
    return;
  }
  xsdk_gpu_set_target(FH_PM4_WIDTH, FH_PM4_HEIGHT);
  fhGXPM4DemoBind(fhGXTextureActive() ? 1 : 0);
  xsdk_gpu_set_vertices(0, xsdk_gpu_address(sVertices), sizeof(sTriangle));
  xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, 3);
  xsdk_gpu_resolve(address, FH_PM4_WIDTH, FH_PM4_HEIGHT, 0xFF202020u);
}

void fhGXPM4DemoClose(void) {
  if (sVertices != NULL) {
    xsdk_gpu_free(sVertices);
    sVertices = NULL;
  }
  xsdk_shader_free(&sPixel);
  xsdk_shader_free(&sVertex);
  xsdk_shader_free(&sTexturePixel);
  xsdk_shader_free(&sTextureVertex);
  sLoaded = 0;
}
