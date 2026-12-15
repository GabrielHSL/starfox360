#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dolphin/dvd.h>

static int sCallbacks;
static s32 sLastResult;
static void* sLastInfo;

static void on_read(s32 result, DVDFileInfo* info) {
  sCallbacks++;
  sLastResult = result;
  sLastInfo = info;
}

static int check(const char* path) {
  DVDFileInfo info;
  unsigned char buf[64];
  unsigned char disk[64];
  FILE* f;
  s32 read;
  int ok = 1;

  if (!DVDOpen(path, &info)) {
    printf("FAIL open %s\n", path);
    return 0;
  }
  f = fopen(getenv("FOXHOLLOW_ISO"), "rb");
  if (f == NULL) {
    printf("FAIL reopen\n");
    return 0;
  }
  fseek(f, (long)info.startAddr, SEEK_SET);
  if (fread(disk, 1, sizeof(disk), f) != sizeof(disk)) {
    fclose(f);
    printf("FAIL read iso %s\n", path);
    return 0;
  }
  fclose(f);

  sCallbacks = 0;
  if (!DVDReadAsyncPrio(&info, buf, sizeof(buf), 0, on_read, 2)) {
    printf("FAIL async %s\n", path);
    return 0;
  }
  if (sCallbacks != 0) {
    printf("FAIL callback ran before flush\n");
    ok = 0;
  }
  DVDGetDriveStatus();
  if (sCallbacks != 1 || sLastResult != (s32)sizeof(buf) || sLastInfo != &info) {
    printf("FAIL callback %s count=%d result=%d\n", path, sCallbacks, (int)sLastResult);
    ok = 0;
  }
  if (memcmp(buf, disk, sizeof(buf)) != 0) {
    printf("FAIL data mismatch %s\n", path);
    ok = 0;
  }
  read = DVDReadPrio(&info, buf, sizeof(buf), 0, 2);
  if (read != (s32)sizeof(buf) || memcmp(buf, disk, sizeof(buf)) != 0) {
    printf("FAIL sync %s\n", path);
    ok = 0;
  }
  if (!DVDClose(&info)) {
    printf("FAIL close %s\n", path);
    ok = 0;
  }
  if (ok) {
    printf("ok %-40s off=0x%08x len=0x%x\n", path, info.startAddr, info.length);
  }
  return ok;
}

int main(void) {
  char pathOut[256];
  s32 entry;
  int ok = 1;
  if (getenv("FOXHOLLOW_ISO") == NULL) {
    fprintf(stderr, "set FOXHOLLOW_ISO\n");
    return 2;
  }
  DVDInit();
  if (!DVDCheckDisk()) {
    printf("FAIL disk\n");
    return 1;
  }

  ok &= check("/animtest/animcurv.bin");
  ok &= check("animtest/ANIMCURV.bin");
  ok &= check("/arwing/ANIM.BIN");
  ok &= check("/audio/data/Music.bin");
  ok &= check("/audio/starfoxm.sam");

  entry = DVDConvertPathToEntrynum("/audio/data/Music.bin");
  if (entry < 0 || !DVDConvertEntrynumToPath(entry, pathOut, sizeof(pathOut))) {
    printf("FAIL path roundtrip\n");
    ok = 0;
  } else if (strcmp(pathOut, "/audio/data/Music.bin") != 0) {
    printf("FAIL roundtrip got %s\n", pathOut);
    ok = 0;
  } else {
    printf("ok roundtrip %s entry=%d\n", pathOut, (int)entry);
  }

  if (DVDConvertPathToEntrynum("/no/such/file.bin") >= 0) {
    printf("FAIL missing path resolved\n");
    ok = 0;
  }

  printf(ok ? "ALL OK\n" : "FAILURES\n");
  return ok ? 0 : 1;
}
