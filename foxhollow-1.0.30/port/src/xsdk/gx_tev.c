#include <stdint.h>
#include <string.h>

#include <dolphin/gx.h>
#include <xsdk/log.h>

#define FH_GX_TEV_STAGES 16

static u8 sStageCount;
static u8 sTexCoordCount;
static u8 sChanCount;
static GXTexCoordID sTevCoord[FH_GX_TEV_STAGES];
static GXTexMapID sTevMap[FH_GX_TEV_STAGES];
static GXChannelID sTevChan[FH_GX_TEV_STAGES];
static GXTevColorArg sColorArgA[FH_GX_TEV_STAGES];
static GXTevColorArg sColorArgB[FH_GX_TEV_STAGES];
static GXTevColorArg sColorArgC[FH_GX_TEV_STAGES];
static GXTevColorArg sColorArgD[FH_GX_TEV_STAGES];
static GXTevAlphaArg sAlphaArgA[FH_GX_TEV_STAGES];
static GXTevAlphaArg sAlphaArgB[FH_GX_TEV_STAGES];
static GXTevAlphaArg sAlphaArgC[FH_GX_TEV_STAGES];
static GXTevAlphaArg sAlphaArgD[FH_GX_TEV_STAGES];
static GXTevStageID sLastStage;
static GXTevOp sColorOp[FH_GX_TEV_STAGES];
static GXTevOp sAlphaOp[FH_GX_TEV_STAGES];

void fhGXTevInit(void) {
  memset(sTevCoord, 0, sizeof(sTevCoord));
  memset(sTevMap, 0, sizeof(sTevMap));
  memset(sTevChan, 0, sizeof(sTevChan));
  memset(sColorArgA, 0, sizeof(sColorArgA));
  memset(sColorArgB, 0, sizeof(sColorArgB));
  memset(sColorArgC, 0, sizeof(sColorArgC));
  memset(sColorArgD, 0, sizeof(sColorArgD));
  memset(sAlphaArgA, 0, sizeof(sAlphaArgA));
  memset(sAlphaArgB, 0, sizeof(sAlphaArgB));
  memset(sAlphaArgC, 0, sizeof(sAlphaArgC));
  memset(sAlphaArgD, 0, sizeof(sAlphaArgD));
  memset(sColorOp, 0, sizeof(sColorOp));
  memset(sAlphaOp, 0, sizeof(sAlphaOp));
  sStageCount = 0;
  sTexCoordCount = 0;
  sChanCount = 0;
  sLastStage = GX_TEVSTAGE0;
}

void fhGXTevSetNumStages(u8 count) {
  sStageCount = count;
}

void fhGXTevSetNumTexGens(u8 count) {
  sTexCoordCount = count;
}

void fhGXTevSetNumChans(u8 count) {
  sChanCount = count;
}

void fhGXTevSetOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID chan) {
  u32 index = (u32)stage;
  if (index >= FH_GX_TEV_STAGES) {
    return;
  }
  sTevCoord[index] = coord;
  sTevMap[index] = map;
  sTevChan[index] = chan;
  sLastStage = stage;
}

void fhGXTevSetColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) {
  u32 index = (u32)stage;
  if (index >= FH_GX_TEV_STAGES) return;
  sColorArgA[index] = a;
  sColorArgB[index] = b;
  sColorArgC[index] = c;
  sColorArgD[index] = d;
}

void fhGXTevSetAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) {
  u32 index = (u32)stage;
  if (index >= FH_GX_TEV_STAGES) return;
  sAlphaArgA[index] = a;
  sAlphaArgB[index] = b;
  sAlphaArgC[index] = c;
  sAlphaArgD[index] = d;
}

void fhGXTevSetColorOp(GXTevStageID stage, GXTevOp op) {
  u32 index = (u32)stage;
  if (index < FH_GX_TEV_STAGES) sColorOp[index] = op;
}

void fhGXTevSetAlphaOp(GXTevStageID stage, GXTevOp op) {
  u32 index = (u32)stage;
  if (index < FH_GX_TEV_STAGES) sAlphaOp[index] = op;
}

void fhGXTevStats(void) {
  static u32 sLogCount;
  sLogCount++;
  if (sLogCount > 12 && (sLogCount % 600u) != 0) {
    return;
  }
  xsdk_log_write("gx_tev: stages=%u texgens=%u chans=%u last=%u",
                 sStageCount, sTexCoordCount, sChanCount, (unsigned)sLastStage);
}
