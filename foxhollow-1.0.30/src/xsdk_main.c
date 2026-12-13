#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/thread.h>

#ifndef FOXHOLLOW_VERSION
#define FOXHOLLOW_VERSION "0.0.0"
#endif

static void probe_disc(const char* path) {
  struct stat info;
  if (stat(path, &info) == 0) {
    xsdk_log_write("bringup: disc found at %s (%lld bytes)", path, (long long)info.st_size);
  } else {
    xsdk_log_write("bringup: disc not found at %s", path);
  }
}

int main(void) {
  MM_QUERY_STATISTICS_RESULT memory;
  const char* disc = "game:\\Star Fox Adventures (USA) (v1.00).iso";

  xsdk_log_write("bringup: Foxhollow %s on XSDK", FOXHOLLOW_VERSION);
  xsdk_log_write("bringup: built %s %s", __DATE__, __TIME__);
  xsdk_log_write("bringup: pointer %u bytes, byte order %s", (unsigned)sizeof(void*),
                 __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? "big-endian" : "little-endian");
  xsdk_log_write("bringup: image %s", ExLoadedImageName != NULL ? ExLoadedImageName : "(unknown)");

  if (NT_SUCCESS(MmQueryStatistics(&memory))) {
    xsdk_log_write("bringup: memory %u MiB total, %u MiB available", (unsigned)(memory.total_physical_pages / 256),
                   (unsigned)(memory.title.available_pages / 256));
  }

  probe_disc(disc);

  xsdk_log_write("bringup: done, exiting in 1 s");
  (void)xsdk_thread_sleep(1000);
  return 0;
}
