#include <stdint.h>
#include <dolphin/types.h>
#include <dolphin/ar.h>

u8* fhAramBase(void);

u32 ARGetBaseAddress(void) {
  u8* base = fhAramBase();
  return base != NULL ? (u32)(uintptr_t)base : 0x4000;
}
