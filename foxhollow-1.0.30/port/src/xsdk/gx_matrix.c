#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/gpu.h>
#include <xsdk/log.h>

#define FH_GX_MATRIX_COUNT 16

static float sPosMatrices[FH_GX_MATRIX_COUNT][3][4];
static float sProjection[4][4];
static u32 sCurrentMatrix;
static GXProjectionType sProjectionType;

static void fhGXMatrixLog(const char* phase) {
  static u32 sLogCount;
  sLogCount++;
  if (sLogCount > 12 && (sLogCount % 600u) != 0) {
    return;
  }
  xsdk_log_write("gx_matrix: %s current=%u projection=%u", phase,
                 sCurrentMatrix, (unsigned)sProjectionType);
}

void fhGXMatrixInit(void) {
  memset(sPosMatrices, 0, sizeof(sPosMatrices));
  memset(sProjection, 0, sizeof(sProjection));
  sCurrentMatrix = 0;
  sProjectionType = GX_PERSPECTIVE;
  sPosMatrices[0][0][0] = 1.0f;
  sPosMatrices[0][1][1] = 1.0f;
  sPosMatrices[0][2][2] = 1.0f;
}

void fhGXMatrixLoadPosition(const void* matrix, u32 id) {
  if (matrix == NULL || id >= FH_GX_MATRIX_COUNT) {
    return;
  }
  memcpy(sPosMatrices[id], matrix, sizeof(sPosMatrices[id]));
  fhGXMatrixLog("position-loaded");
}

void fhGXMatrixLoadNormal(const void* matrix, u32 id) {
  if (matrix == NULL || id >= FH_GX_MATRIX_COUNT) {
    return;
  }
  fhGXMatrixLog("normal-loaded");
}

void fhGXMatrixSetCurrent(u32 id) {
  sCurrentMatrix = id < FH_GX_MATRIX_COUNT ? id : 0;
}

void fhGXMatrixSetProjection(const void* matrix, GXProjectionType type) {
  if (matrix == NULL) {
    return;
  }
  sProjectionType = type;
  memcpy(sProjection, matrix, sizeof(sProjection));
  fhGXMatrixLog("projection-loaded");
}

void fhGXMatrixApplyConstants(void) {
  float constants[64];
  memset(constants, 0, sizeof(constants));
  memcpy(constants, sPosMatrices[sCurrentMatrix], 12 * sizeof(float));
  memcpy(constants + 16, sProjection, 16 * sizeof(float));
  xsdk_gpu_set_vertex_constants(0, constants, 32);
}

u32 fhGXMatrixCurrent(void) {
  return sCurrentMatrix;
}

void fhGXMatrixCurrentPair(float pos[12], float proj[16]) {
  memcpy(pos, sPosMatrices[sCurrentMatrix], 12 * sizeof(float));
  memcpy(proj, sProjection, 16 * sizeof(float));
}
