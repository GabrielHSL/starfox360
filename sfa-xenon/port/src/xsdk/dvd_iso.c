#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <dolphin/dvd.h>

#ifdef FH_DVD_HOST_TEST
#define fh_dvd_log(...) ((void)0)
#else
#include <xsdk/log.h>
#define fh_dvd_log(...) xsdk_log_write(__VA_ARGS__)
#endif

#define FH_DVD_MAX_PENDING 16
#define FH_DVD_PATH_BYTES 512

typedef struct {
  DVDCallback callback;
  DVDFileInfo* fileInfo;
  s32 result;
} FhPendingCallback;

static FILE* sIso;
static u32 sIsoSize;
static u8* sFst;
static u32 sFstLength;
static u32 sEntryCount;
static u32 sStringBase;
static u32* sParent;
static s32 sCurrentDir;
static DVDDiskID sDiskId;
static FhPendingCallback sPending[FH_DVD_MAX_PENDING];
static u32 sPendingCount;
static int sFlushing;

static u32 fh_be32(const u8* p) {
  return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

static u32 fh_entry_word(u32 index, u32 word) {
  if (index == 0) {
    if (word == 0) {
      return 0x01000000u;
    }
    if (word == 2) {
      return sEntryCount;
    }
    return 0;
  }
  return fh_be32(sFst + 12u + (index - 1u) * 12u + word * 4u);
}

static u32 fh_entry_name_offset(u32 index) {
  return fh_entry_word(index, 0) & 0x00FFFFFFu;
}

static int fh_entry_is_dir(u32 index) {
  return (fh_entry_word(index, 0) >> 24) != 0;
}

static const char* fh_entry_name(u32 index) {
  if (index == 0) {
    return "";
  }
  return (const char*)(sFst + sStringBase + fh_entry_name_offset(index));
}

static int fh_name_equal(const char* a, const char* b, size_t length) {
  size_t i;
  for (i = 0; i < length; i++) {
    char ca = a[i];
    char cb = b[i];
    if (ca >= 'A' && ca <= 'Z') {
      ca = (char)(ca - 'A' + 'a');
    }
    if (cb >= 'A' && cb <= 'Z') {
      cb = (char)(cb - 'A' + 'a');
    }
    if (ca != cb || ca == '\0') {
      return 0;
    }
  }
  return a[length] == '\0';
}

static s32 fh_find_in_dir(u32 dir, const char* name, size_t length) {
  u32 index;
  u32 end;
  if (dir >= sEntryCount || !fh_entry_is_dir(dir)) {
    return -1;
  }
  end = fh_entry_word(dir, 2);
  if (end > sEntryCount) {
    end = sEntryCount;
  }
  index = dir + 1u;
  while (index < end) {
    if (fh_name_equal(fh_entry_name(index), name, length)) {
      return (s32)index;
    }
    u32 next = fh_entry_is_dir(index) ? fh_entry_word(index, 2) : index + 1u;
    if (next <= index) {
      break;
    }
    index = next;
  }
  return -1;
}

static int fh_iso_open(void) {
  char path[FH_DVD_PATH_BYTES];
  const char* env;
  FILE* config;
  static const char* const candidates[] = {
      "game:\\Star Fox Adventures (USA) (v1.00).iso",
      "game:\\foxhollow.iso",
      "Star Fox Adventures (USA) (v1.00).iso",
      "foxhollow.iso",
  };
  size_t i;

  path[0] = '\0';
  env = getenv("FOXHOLLOW_ISO");
  if (env != NULL && env[0] != '\0') {
    snprintf(path, sizeof(path), "%s", env);
  }

  if (path[0] == '\0') {
    config = fopen("game:\\foxhollow_iso.txt", "r");
    if (config == NULL) {
      config = fopen("foxhollow_iso.txt", "r");
    }
    if (config != NULL) {
      if (fgets(path, sizeof(path), config) != NULL) {
        size_t length = strlen(path);
        while (length > 0 && (path[length - 1] == '\n' || path[length - 1] == '\r')) {
          path[--length] = '\0';
        }
      }
      fclose(config);
    }
  }

  for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    const char* candidate = path[0] != '\0' ? path : candidates[i];
    sIso = fopen(candidate, "rb");
    if (sIso != NULL) {
      fh_dvd_log("dvd: iso %s", candidate);
      break;
    }
    if (path[0] != '\0') {
      break;
    }
  }

  if (sIso == NULL) {
    fh_dvd_log("dvd: iso not found (FOXHOLLOW_ISO or game:\\foxhollow_iso.txt)");
    return 0;
  }

  if (fseek(sIso, 0, SEEK_END) != 0) {
    fh_dvd_log("dvd: iso seek failed");
    fclose(sIso);
    sIso = NULL;
    return 0;
  }
  sIsoSize = (u32)ftell(sIso);
  return 1;
}

static int fh_iso_read(u32 offset, void* dst, u32 length) {
  if (sIso == NULL || dst == NULL) {
    return 0;
  }
  if (offset > sIsoSize) {
    return 0;
  }
  if (length > sIsoSize - offset) {
    length = sIsoSize - offset;
  }
  if (fseek(sIso, (long)offset, SEEK_SET) != 0) {
    return 0;
  }
  return fread(dst, 1, length, sIso) == length;
}

static int fh_fst_load(void) {
  u8 header[0x20];
  u32 fstPosition;
  u32 entries;
  if (!fh_iso_read(0x420, header, sizeof(header))) {
    fh_dvd_log("dvd: failed to read boot info");
    return 0;
  }
  fstPosition = fh_be32(header + 4);
  sFstLength = fh_be32(header + 8);
  if (sFstLength < 12) {
    fh_dvd_log("dvd: invalid fst length %u", (unsigned)sFstLength);
    return 0;
  }

  sFst = (u8*)malloc(sFstLength);
  if (sFst == NULL) {
    fh_dvd_log("dvd: out of memory for fst (%u bytes)", (unsigned)sFstLength);
    return 0;
  }
  if (!fh_iso_read(fstPosition, sFst, sFstLength)) {
    fh_dvd_log("dvd: failed to read fst");
    free(sFst);
    sFst = NULL;
    return 0;
  }

  entries = fh_be32(sFst + 8);
  if (entries < 1 || 12u + (entries - 1u) * 12u > sFstLength) {
    fh_dvd_log("dvd: invalid entry count %u", (unsigned)entries);
    free(sFst);
    sFst = NULL;
    return 0;
  }
  sEntryCount = entries;
  sStringBase = 12u + (entries - 1u) * 12u;
  sCurrentDir = 0;

  sParent = (u32*)calloc(entries, sizeof(u32));
  if (sParent == NULL) {
    fh_dvd_log("dvd: out of memory for parent map");
    free(sFst);
    sFst = NULL;
    return 0;
  }
  for (u32 dir = 0; dir < entries; dir++) {
    u32 index;
    u32 end;
    if (!fh_entry_is_dir(dir)) {
      continue;
    }
    end = fh_entry_word(dir, 2);
    if (end > entries) {
      end = entries;
    }
    index = dir + 1u;
    while (index < end) {
      u32 next;
      sParent[index] = dir;
      next = fh_entry_is_dir(index) ? fh_entry_word(index, 2) : index + 1u;
      if (next <= index) {
        break;
      }
      index = next;
    }
  }

  memset(&sDiskId, 0, sizeof(sDiskId));
  if (fh_iso_read(0, &sDiskId, 8)) {
    sDiskId.padding[0] = 0;
  }
  fh_dvd_log("dvd: fst %u entries, %u bytes", (unsigned)sEntryCount, (unsigned)sFstLength);
  return 1;
}

void DVDInit(void) {
  if (sFst != NULL) {
    return;
  }
  if (!fh_iso_open()) {
    return;
  }
  if (!fh_fst_load()) {
    fclose(sIso);
    sIso = NULL;
  }
}

s32 DVDConvertPathToEntrynum(const char* pathPtr) {
  const char* p;
  s32 current;
  if (sFst == NULL) {
    DVDInit();
  }
  if (sFst == NULL || pathPtr == NULL) {
    return -1;
  }

  p = pathPtr;
  if (*p == '/' || *p == '\\') {
    current = 0;
    while (*p == '/' || *p == '\\') {
      p++;
    }
  } else {
    current = sCurrentDir;
  }

  while (*p != '\0') {
    const char* start = p;
    size_t length;
    while (*p != '\0' && *p != '/' && *p != '\\') {
      p++;
    }
    length = (size_t)(p - start);
    while (*p == '/' || *p == '\\') {
      p++;
    }
    if (length == 0) {
      continue;
    }
    if (length == 1 && start[0] == '.') {
      continue;
    }
    if (length == 2 && start[0] == '.' && start[1] == '.') {
      current = (s32)fh_entry_word((u32)current, 1);
      continue;
    }
    current = fh_find_in_dir((u32)current, start, length);
    if (current < 0) {
      return -1;
    }
  }
  return current;
}

BOOL DVDConvertEntrynumToPath(s32 entrynum, char* path, u32 maxlen) {
  char scratch[FH_DVD_PATH_BYTES];
  u32 length = 0;
  s32 current;
  if (sFst == NULL || path == NULL || maxlen == 0) {
    return FALSE;
  }
  if (entrynum < 0 || (u32)entrynum >= sEntryCount) {
    return FALSE;
  }
  path[0] = '\0';
  current = entrynum;
  scratch[0] = '\0';
  while (current > 0) {
    const char* name = fh_entry_name((u32)current);
    size_t nameLength = strlen(name);
    if (length + nameLength + 2 >= sizeof(scratch)) {
      break;
    }
    memmove(scratch + nameLength + 1, scratch, length + 1);
    scratch[0] = '/';
    memcpy(scratch + 1, name, nameLength);
    length += (u32)nameLength + 1;
    current = (s32)sParent[(u32)current];
  }
  if (length >= maxlen) {
    return FALSE;
  }
  memcpy(path, scratch, length + 1);
  return TRUE;
}

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo* fileInfo) {
  u32 offset;
  u32 length;
  if (sFst == NULL) {
    DVDInit();
  }
  if (sFst == NULL || fileInfo == NULL) {
    return FALSE;
  }
  if (entrynum <= 0 || (u32)entrynum >= sEntryCount || fh_entry_is_dir((u32)entrynum)) {
    return FALSE;
  }
  offset = fh_entry_word((u32)entrynum, 1);
  length = fh_entry_word((u32)entrynum, 2);
  memset(fileInfo, 0, sizeof(*fileInfo));
  fileInfo->startAddr = offset;
  fileInfo->length = length;
  fileInfo->cb.state = DVD_STATE_END;
  fileInfo->cb.userData = (void*)(uintptr_t)(entrynum + 1);
  return TRUE;
}

BOOL DVDOpen(const char* fileName, DVDFileInfo* fileInfo) {
  s32 entrynum = DVDConvertPathToEntrynum(fileName);
  if (entrynum < 0) {
    fh_dvd_log("dvd: %s not found", fileName != NULL ? fileName : "(null)");
    return FALSE;
  }
  return DVDFastOpen(entrynum, fileInfo);
}

BOOL DVDClose(DVDFileInfo* fileInfo) {
  if (fileInfo == NULL) {
    return FALSE;
  }
  fileInfo->cb.state = DVD_STATE_END;
  fileInfo->cb.userData = NULL;
  fileInfo->callback = NULL;
  return TRUE;
}

static void fh_queue_callback(DVDFileInfo* fileInfo, DVDCallback callback, s32 result) {
  if (callback == NULL) {
    return;
  }
  if (sPendingCount >= FH_DVD_MAX_PENDING) {
    s32 dropped = sPending[0].result;
    DVDCallback droppedCallback = sPending[0].callback;
    DVDFileInfo* droppedInfo = sPending[0].fileInfo;
    memmove(&sPending[0], &sPending[1], sizeof(sPending[0]) * (FH_DVD_MAX_PENDING - 1));
    sPendingCount--;
    (void)dropped;
    droppedCallback(dropped, droppedInfo);
  }
  sPending[sPendingCount].callback = callback;
  sPending[sPendingCount].fileInfo = fileInfo;
  sPending[sPendingCount].result = result;
  sPendingCount++;
}

static void fh_flush_callbacks(void) {
  u32 index;
  if (sFlushing) {
    return;
  }
  sFlushing = 1;
  index = 0;
  while (index < sPendingCount) {
    FhPendingCallback pending = sPending[index];
    memmove(&sPending[index], &sPending[index + 1], sizeof(sPending[0]) * (sPendingCount - index - 1));
    sPendingCount--;
    pending.callback(pending.result, pending.fileInfo);
  }
  sFlushing = 0;
}

static s32 fh_read_file(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset) {
  u32 available;
  u32 bytes;
  u32 discOffset;

  if (fileInfo == NULL || addr == NULL || length < 0 || offset < 0) {
    return DVD_RESULT_FATAL_ERROR;
  }
  if (length == 0) {
    return 0;
  }
  discOffset = fileInfo->startAddr + (u32)offset;
  if (discOffset >= sIsoSize) {
    return DVD_RESULT_FATAL_ERROR;
  }
  available = sIsoSize - discOffset;
  bytes = (u32)length < available ? (u32)length : available;
  if (!fh_iso_read(discOffset, addr, bytes)) {
    return DVD_RESULT_FATAL_ERROR;
  }
  return (s32)bytes;
}

BOOL DVDReadAsyncPrio(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset,
                      DVDCallback callback, s32 prio) {
  s32 result;
  (void)prio;
  if (fileInfo == NULL) {
    return FALSE;
  }
  fileInfo->callback = callback;
  fileInfo->cb.command = DVD_COMMAND_READ;
  fileInfo->cb.offset = (u32)offset;
  fileInfo->cb.length = (u32)length;
  fileInfo->cb.addr = addr;
  result = fh_read_file(fileInfo, addr, length, offset);
  fileInfo->cb.transferredSize = result > 0 ? (u32)result : 0;
  fileInfo->cb.currTransferSize = fileInfo->cb.transferredSize;
  fileInfo->cb.state = result >= 0 ? DVD_STATE_END : DVD_STATE_FATAL_ERROR;
  fh_queue_callback(fileInfo, callback, result);
  return TRUE;
}

s32 DVDReadPrio(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset, s32 prio) {
  (void)prio;
  return fh_read_file(fileInfo, addr, length, offset);
}

int DVDSeekAsyncPrio(DVDFileInfo* fileInfo, s32 offset, DVDCallback callback, s32 prio) {
  (void)offset;
  (void)prio;
  if (fileInfo == NULL) {
    return FALSE;
  }
  fileInfo->callback = callback;
  fileInfo->cb.state = DVD_STATE_END;
  fh_queue_callback(fileInfo, callback, 0);
  return TRUE;
}

s32 DVDSeekPrio(DVDFileInfo* fileInfo, s32 offset, s32 prio) {
  (void)fileInfo;
  (void)offset;
  (void)prio;
  return 0;
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) {
  fh_flush_callbacks();
  if (block == NULL) {
    return DVD_STATE_FATAL_ERROR;
  }
  return block->state;
}

s32 DVDGetFileInfoStatus(const DVDFileInfo* fileInfo) {
  if (fileInfo == NULL) {
    return DVD_STATE_FATAL_ERROR;
  }
  return fileInfo->cb.state;
}

s32 DVDGetDriveStatus(void) {
  fh_flush_callbacks();
  return DVD_STATE_END;
}

BOOL DVDCheckDisk(void) { return sFst != NULL ? TRUE : FALSE; }

DVDDiskID* DVDGetCurrentDiskID(void) { return &sDiskId; }

BOOL DVDSetAutoInvalidation(BOOL autoInval) {
  (void)autoInval;
  return TRUE;
}

BOOL DVDGetCurrentDir(char* path, u32 maxlen) {
  return DVDConvertEntrynumToPath(sCurrentDir, path, maxlen);
}

BOOL DVDChangeDir(const char* dirName) {
  s32 entry = DVDConvertPathToEntrynum(dirName);
  if (entry < 0 || !fh_entry_is_dir((u32)entry)) {
    return FALSE;
  }
  sCurrentDir = entry;
  return TRUE;
}

s32 DVDCancel(volatile DVDCommandBlock* block) {
  (void)block;
  return DVD_RESULT_GOOD;
}

int DVDCancelAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  (void)block;
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, block);
  }
  return TRUE;
}

int DVDCancelStreamAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  (void)block;
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, block);
  }
  return TRUE;
}

BOOL DVDPrepareStreamAsync(DVDFileInfo* fileInfo, u32 length, u32 offset, DVDCallback callback) {
  (void)fileInfo;
  (void)length;
  (void)offset;
  if (callback != NULL) {
    callback(0, fileInfo);
  }
  return TRUE;
}

int DVDGetStreamPlayAddrAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  (void)block;
  if (callback != NULL) {
    callback(0, block);
  }
  return TRUE;
}

int DVDStopStreamAtEndAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  (void)block;
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, block);
  }
  return TRUE;
}
