#ifndef XSDK_GX_TEV_H
#define XSDK_GX_TEV_H

#include <dolphin/gx.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGXTevInit(void);
void fhGXTevSetNumStages(u8 count);
void fhGXTevSetNumTexGens(u8 count);
void fhGXTevSetNumChans(u8 count);
void fhGXTevSetOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID chan);
void fhGXTevStats(void);
void fhGXTevSetColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d);
void fhGXTevSetAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d);
void fhGXTevSetColorOp(GXTevStageID stage, GXTevOp op);
void fhGXTevSetAlphaOp(GXTevStageID stage, GXTevOp op);

#ifdef __cplusplus
}
#endif

#endif
