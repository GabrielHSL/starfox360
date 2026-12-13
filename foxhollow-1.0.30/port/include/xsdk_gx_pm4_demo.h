#ifndef XSDK_GX_PM4_DEMO_H
#define XSDK_GX_PM4_DEMO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int fhGXPM4DemoInit(void);
void fhGXPM4DemoDraw(uint32_t address);
void fhGXPM4DemoClose(void);
void fhGXPM4DemoSetTextureMode(int textureMode);
void fhGXPM4DemoBind(int textureMode);

#ifdef __cplusplus
}
#endif

#endif
