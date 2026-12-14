#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <dolphin/dvd.h>
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/thread.h>
#include <xsdk/gpu.h>
#include <xsdk/present.h>
#ifdef FOXHOLLOW_AURORA_GX
#include <aurora/aurora.h>
#endif
#include "xsdk_gx_pm4_demo.h"
#include "xsdk_gx_vertex_stream.h"
#include "xsdk_gx_texture.h"

#include "foxhollow_compat.h"

#ifndef FOXHOLLOW_VERSION
#define FOXHOLLOW_VERSION "0.0.0"
#endif

int gameMain(int argc, char** argv);

#ifdef FOXHOLLOW_AURORA_GX
static void auroraLogForward(AuroraLogLevel level, const char* module, const char* message, unsigned int len) {
  char buf[384];
  unsigned int n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
  for (unsigned int i = 0; i < n; i++) {
    buf[i] = message[i];
  }
  buf[n] = '\0';
  xsdk_log_write("aurora[%d] %s: %s", (int)level, module != NULL ? module : "?", buf);
}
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

static int probe_dvd(void) {
  DVDFileInfo info;
  unsigned char buffer[32];
  s32 read;

  DVDInit();
  if (!DVDCheckDisk()) {
    xsdk_log_write("bringup: dvd unavailable");
    return 0;
  }
  if (!DVDOpen("/animtest/animcurv.bin", &info)) {
    xsdk_log_write("bringup: dvd open failed");
    return 0;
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
  return 1;
}

static void close_graphics(NTSTATUS presentStatus, NTSTATUS gpuStatus) {
  if (NT_SUCCESS(presentStatus)) {
    xsdk_present_close();
  }
#ifndef FOXHOLLOW_AURORA_GX
  fhGXTextureClose();
  fhGXVertexStreamClose();
  fhGXPM4DemoClose();
#endif
  if (NT_SUCCESS(gpuStatus)) {
    (void)xsdk_gpu_close();
  }
}

static int file_exists(const char* path) {
  struct stat info;
  return stat(path, &info) == 0;
}

int main(int argc, char** argv) {
  MM_QUERY_STATISTICS_RESULT memory;
  const char* disc = "game:\\Star Fox Adventures (USA) (v1.00).iso";
  int haveDisc;
  NTSTATUS gpuStatus;
  NTSTATUS presentStatus;
  uint32_t width = 0;
  uint32_t height = 0;

  {
    FILE* bootmark = fopen("game:\\bootmark.txt", "wb");
    if (bootmark != NULL) {
      fputs("alpha10 boot\n", bootmark);
      fclose(bootmark);
    }
  }
  xsdk_log_write("bringup: log at %s", xsdk_log_path() != NULL ? xsdk_log_path() : "(none)");
  xsdk_log_write("bringup: Foxhollow %s on XSDK", FOXHOLLOW_VERSION);
  xsdk_log_write("bringup: built %s %s", __DATE__, __TIME__);
  xsdk_log_write("bringup: pointer %u bytes, byte order %s", (unsigned)sizeof(void*),
                 __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ ? "big-endian" : "little-endian");
  xsdk_log_write("bringup: command line argc=%d", argc);
  if (argv != NULL && argv[0] != NULL) {
    xsdk_log_write("bringup: argv0=%s", argv[0]);
  }

  const unsigned int swapped = fhSwap32(0x01020304u);
  xsdk_log_write("bringup: fhSwap32 identity %s (0x%08X)", swapped == 0x01020304u ? "yes" : "no", swapped);

  if (NT_SUCCESS(MmQueryStatistics(&memory))) {
    xsdk_log_write("bringup: memory %u MiB total, %u MiB available", (unsigned)(memory.total_physical_pages / 256),
                   (unsigned)(memory.title.available_pages / 256));
  }

  probe_disc(disc);
  haveDisc = probe_dvd();

#ifdef FOXHOLLOW_AURORA_GX
  AuroraConfig config = {0};
  config.desiredBackend = BACKEND_AUTO;
  config.mem1Size = 92 * 1024 * 1024;
  config.mem2Size = 24 * 1024 * 1024;
  config.logCallback = auroraLogForward;
  config.logLevel = LOG_DEBUG;
  config.pipelineJobs = 1;
  setenv("AURORA_TEX_PRECONVERT", "0", 1);
  setenv("AURORA_CMPR_BC1", "0", 1);
  xsdk_log_write("bringup: calling aurora_initialize");
  AuroraInfo auroraInfo = aurora_initialize(argc, argv, &config);
  gpuStatus = (NTSTATUS)0;
  presentStatus = (NTSTATUS)0;
  xsdk_log_write("bringup: aurora-xenon initialized backend=%d window=%p", (int)auroraInfo.backend, auroraInfo.window);
#ifdef FOXHOLLOW_AURORA_NULL
  gpuStatus = xsdk_gpu_open();
  presentStatus = NT_SUCCESS(gpuStatus) ? xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &width, &height) : (NTSTATUS)0;
  xsdk_log_write("bringup: null backend, present opened for retrace ticks %ux%u", (unsigned)width, (unsigned)height);
#endif
#else
  gpuStatus = xsdk_gpu_open();
  if (!NT_SUCCESS(gpuStatus)) {
    xsdk_log_write("bringup: xsdk_gpu_open failed 0x%08X", (unsigned)gpuStatus);
  }

  presentStatus = NT_SUCCESS(gpuStatus)
                      ? xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &width, &height)
                      : (NTSTATUS)0;
  if (NT_SUCCESS(presentStatus)) {
    xsdk_log_write("bringup: present 720p %ux%u", (unsigned)width, (unsigned)height);
  } else if (NT_SUCCESS(gpuStatus)) {
    xsdk_log_write("bringup: xsdk_present_open failed 0x%08X", (unsigned)presentStatus);
  }
#endif

  if (file_exists("game:\\foxhollow_probe.txt")) {
    xsdk_log_write("bringup: foxhollow_probe.txt present, exiting in 1 s");
    (void)xsdk_thread_sleep(1000);
    close_graphics(presentStatus, gpuStatus);
    return 0;
  }
  if (!haveDisc) {
    xsdk_log_write("bringup: no game ISO, exiting in 1 s");
    (void)xsdk_thread_sleep(1000);
    close_graphics(presentStatus, gpuStatus);
    return 1;
  }

#ifndef FOXHOLLOW_AURORA_GX
  if (!NT_SUCCESS(gpuStatus) || !NT_SUCCESS(presentStatus)) {
    xsdk_log_write("bringup: graphics unavailable, aborting gameMain");
    close_graphics(presentStatus, gpuStatus);
    return 1;
  }
#endif

  xsdk_log_write("bringup: starting gameMain");
  {
    int result = gameMain(argc, argv);
    close_graphics(presentStatus, gpuStatus);
    return result;
  }
}
