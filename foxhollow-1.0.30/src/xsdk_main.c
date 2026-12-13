#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

#include <dolphin/dvd.h>
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/thread.h>

#include "foxhollow_compat.h"

#ifndef FOXHOLLOW_VERSION
#define FOXHOLLOW_VERSION "0.0.0"
#endif

static void probe_disc(const char* path) {
  struct stat info;
  unsigned char header[0x60];
  FILE* file;
  size_t got;

  if (stat(path, &info) != 0) {
    xsdk_log_write("bringup: disc not found at %s", path);
    return;
  }
  xsdk_log_write("bringup: disc found at %s (%lld bytes)", path, (long long)info.st_size);

  file = fopen(path, "rb");
  if (file == NULL) {
    xsdk_log_write("bringup: failed to open disc image");
    return;
  }
  got = fread(header, 1, sizeof(header), file);
  fclose(file);
  if (got < 0x20) {
    xsdk_log_write("bringup: disc header too short (%u bytes)", (unsigned)got);
    return;
  }
  xsdk_log_write("bringup: disc id %.4s%.2s revision %u magic 0x%08X", header, header + 4, header[7],
                 fhReadBE32(header + 0x1C));
  if (got >= 0x60) {
    xsdk_log_write("bringup: title %s", (const char*)(header + 0x20));
  }
}

static void probe_dvd(void) {
  DVDFileInfo info;
  unsigned char buffer[32];
  s32 read;

  DVDInit();
  if (!DVDCheckDisk()) {
    xsdk_log_write("bringup: dvd unavailable");
    return;
  }
  if (!DVDOpen("/animtest/animcurv.bin", &info)) {
    xsdk_log_write("bringup: dvd open failed");
    return;
  }
  xsdk_log_write("bringup: dvd animtest/animcurv.bin offset 0x%08X length 0x%X", info.startAddr, info.length);
  read = DVDReadPrio(&info, buffer, sizeof(buffer), 0, 2);
  if (read == (s32)sizeof(buffer)) {
    xsdk_log_write("bringup: dvd read %d bytes, first %02X %02X %02X %02X", read, buffer[0], buffer[1], buffer[2],
                   buffer[3]);
  } else {
    xsdk_log_write("bringup: dvd read failed (%d)", read);
  }
  DVDClose(&info);
}

int main(void) {
  MM_QUERY_STATISTICS_RESULT memory;
  const char* disc = "game:\\Star Fox Adventures (USA) (v1.00).iso";

  xsdk_log_write("bringup: Foxhollow %s on XSDK", FOXHOLLOW_VERSION);
  xsdk_log_write("bringup: built %s %s", __DATE__, __TIME__);
  xsdk_log_write("bringup: pointer %u bytes, byte order %s", (unsigned)sizeof(void*),
                 __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? "big-endian" : "little-endian");
  xsdk_log_write("bringup: image %s", ExLoadedImageName != NULL ? ExLoadedImageName : "(unknown)");

  const unsigned int swapped = fhSwap32(0x01020304u);
  xsdk_log_write("bringup: fhSwap32 identity %s (0x%08X)", swapped == 0x01020304u ? "yes" : "no", swapped);

  if (NT_SUCCESS(MmQueryStatistics(&memory))) {
    xsdk_log_write("bringup: memory %u MiB total, %u MiB available", (unsigned)(memory.total_physical_pages / 256),
                   (unsigned)(memory.title.available_pages / 256));
  }

  probe_disc(disc);
  probe_dvd();

  xsdk_log_write("bringup: done, exiting in 1 s");
  (void)xsdk_thread_sleep(1000);
  return 0;
}
