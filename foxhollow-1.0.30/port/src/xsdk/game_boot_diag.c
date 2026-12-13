#include "foxhollow_compat.h"

#ifdef __XSDK__
#include <xsdk/log.h>
#endif

void fhGameBootDiag(const char* phase) {
#ifdef __XSDK__
  xsdk_log_write("game: boot phase: %s", phase != NULL ? phase : "(null)");
#else
  (void)phase;
#endif
}
