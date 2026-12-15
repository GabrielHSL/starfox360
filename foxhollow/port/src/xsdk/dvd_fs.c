#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <dolphin/ai.h>
#include <dolphin/dvd.h>

#ifndef FH_DVD_HOST_TEST
#include <xsdk/log.h>
#define fh_dvd_log(...) xsdk_log_write(__VA_ARGS__)
#else
#define fh_dvd_log(...) ((void)0)
#endif

#define FH_DVD_MAX_PENDING 16
#define FH_DVD_PATH_BYTES 512

typedef struct {
  DVDCallback callback;
  DVDFileInfo* fileInfo;
  s32 result;
} FhPendingCallback;

typedef struct {
  char* path;
  FILE* handle;
} FhOpenFile;

static char sDataRoot[FH_DVD_PATH_BYTES];
static s32 sCurrentDir;
static DVDDiskID sDiskId;
static FhPendingCallback sPending[FH_DVD_MAX_PENDING];
static u32 sPendingCount;
static int sFlushing;

static int fh_ascii_equal(char a, char b) {
  if (a >= 'A' && a <= 'Z') {
    a = (char)(a - 'A' + 'a');
  }
  if (b >= 'A' && b <= 'Z') {
    b = (char)(b - 'A' + 'a');
  }
  return a == b;
}

static int fh_component_equal(const char* a, const char* b) {
  size_t i;
  for (i = 0; a[i] != '\0' && b[i] != '\0'; i++) {
    if (!fh_ascii_equal(a[i], b[i])) {
      return 0;
    }
  }
  return a[i] == '\0' && b[i] == '\0';
}

static char* fh_join(const char* base, const char* component) {
  size_t baseLength = strlen(base);
  size_t componentLength = strlen(component);
  char* path = (char*)malloc(baseLength + componentLength + 2);
  if (path == NULL) {
    return NULL;
  }
  memcpy(path, base, baseLength);
  if (baseLength > 0 && path[baseLength - 1] != '/' && path[baseLength - 1] != '\\') {
    path[baseLength++] = '/';
  }
  memcpy(path + baseLength, component, componentLength + 1);
  return path;
}

static int fh_resolve_component(const char* dir, const char* component, char* out, size_t capacity) {
  DIR* handle;
  struct dirent* entry;
  size_t length;
  char* candidate;
  struct stat info;

  candidate = fh_join(dir, component);
  if (candidate != NULL) {
    length = strlen(candidate);
    if (length + 1 <= capacity && stat(candidate, &info) == 0) {
      memcpy(out, candidate, length + 1);
      free(candidate);
      return 1;
    }
    free(candidate);
  }

  handle = opendir(dir);
  if (handle == NULL) {
    return 0;
  }
  while ((entry = readdir(handle)) != NULL) {
    if (fh_component_equal(entry->d_name, component)) {
      candidate = fh_join(dir, entry->d_name);
      if (candidate == NULL) {
        closedir(handle);
        return 0;
      }
      length = strlen(candidate);
      if (length + 1 > capacity) {
        free(candidate);
        closedir(handle);
        return 0;
      }
      memcpy(out, candidate, length + 1);
      free(candidate);
      closedir(handle);
      return 1;
    }
  }
  closedir(handle);
  return 0;
}

static int fh_is_file(const char* path) {
  struct stat info;
  return stat(path, &info) == 0 && S_ISREG(info.st_mode);
}

static int fh_is_dir(const char* path) {
  struct stat info;
  return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

static int fh_file_size(const char* path, u32* size) {
  struct stat info;
  if (stat(path, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0 ||
      (uint64_t)info.st_size > UINT32_MAX) {
    return 0;
  }
  *size = (u32)info.st_size;
  return 1;
}

static int fh_try_root(const char* root) {
  char test[FH_DVD_PATH_BYTES];
  snprintf(test, sizeof(test), "%s/files", root);
  if (fh_is_dir(test)) {
    snprintf(sDataRoot, sizeof(sDataRoot), "%s/files", root);
    return 1;
  }
  if (fh_is_dir(root) && fh_is_dir(root)) {
    snprintf(test, sizeof(test), "%s", root);
    snprintf(sDataRoot, sizeof(sDataRoot), "%s", test);
    return 1;
  }
  return 0;
}

static int fh_find_roots(void) {
#ifndef __XSDK__
  const char* env = getenv("FOXHOLLOW_DATA");
  if (env != NULL && env[0] != '\0') {
    if (fh_try_root(env)) {
      return 1;
    }
  }
#endif

#ifdef FH_DVD_HOST_TEST
  if (fh_try_root("/tmp/opencode/starfox360_extract")) {
    return 1;
  }
  if (fh_try_root("/tmp/opencode/starfox360_release")) {
    return 1;
  }
#else
  if (fh_try_root("game:\\foxhollow")) {
    return 1;
  }
  if (fh_try_root("game:\\files")) {
    return 1;
  }
#endif
  if (fh_try_root("files")) {
    return 1;
  }
  if (fh_try_root(".")) {
    return 1;
  }
  return 0;
}

void DVDInit(void) {
  sDataRoot[0] = '\0';
  sPendingCount = 0;
  sCurrentDir = 0;
  memset(&sDiskId, 0, sizeof(sDiskId));
  memcpy(sDiskId.gameName, "GSAE", 4);
  memcpy(sDiskId.company, "01", 2);
  sDiskId.diskNumber = 0;
  sDiskId.gameVersion = 0;
  if (fh_find_roots()) {
    fh_dvd_log("dvd_fs: root %s", sDataRoot);
  } else {
    fh_dvd_log("dvd_fs: extracted files not found");
  }
}

static int fh_resolve_path(const char* path, char* out, size_t capacity) {
  const char* p;
  char current[FH_DVD_PATH_BYTES];
  char next[FH_DVD_PATH_BYTES];

  if (sDataRoot[0] == '\0') {
    return 0;
  }
  snprintf(current, sizeof(current), "%s", sDataRoot);
  p = path;
  if (p == NULL) {
    return 0;
  }
  while (*p == '/' || *p == '\\') {
    p++;
  }

  while (*p != '\0') {
    const char* start = p;
    size_t length;
    while (*p != '\0' && *p != '/' && *p != '\\') {
      p++;
    }
    length = (size_t)(p - start);
    if (length == 0) {
      while (*p == '/' || *p == '\\') {
        p++;
      }
      continue;
    }
    if (length == 1 && start[0] == '.') {
      while (*p == '/' || *p == '\\') {
        p++;
      }
      continue;
    }
    if (length == 2 && start[0] == '.' && start[1] == '.') {
      char* slash = strrchr(current, '/');
      if (slash != NULL && slash != current) {
        *slash = '\0';
      }
      while (*p == '/' || *p == '\\') {
        p++;
      }
      continue;
    }
    {
      char component[FH_DVD_PATH_BYTES];
      if (length >= sizeof(component)) {
        return 0;
      }
      memcpy(component, start, length);
      component[length] = '\0';
      if (!fh_resolve_component(current, component, next, sizeof(next))) {
        return 0;
      }
      snprintf(current, sizeof(current), "%s", next);
    }
    while (*p == '/' || *p == '\\') {
      p++;
    }
  }
  snprintf(out, capacity, "%s", current);
  return 1;
}

s32 DVDConvertPathToEntrynum(const char* pathPtr) {
  char resolved[FH_DVD_PATH_BYTES];
  if (!fh_resolve_path(pathPtr, resolved, sizeof(resolved))) {
    return -1;
  }
  if (fh_is_dir(resolved)) {
    return 1;
  }
  if (fh_is_file(resolved)) {
    return 2;
  }
  return -1;
}

BOOL DVDConvertEntrynumToPath(s32 entrynum, char* path, u32 maxlen) {
  const char* text = entrynum == 1 ? "/" : "";
  size_t length;
  if (path == NULL || maxlen == 0) {
    return FALSE;
  }
  length = strlen(text);
  if (length + 1 > maxlen) {
    return FALSE;
  }
  memcpy(path, text, length + 1);
  return TRUE;
}

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo* fileInfo) {
  (void)entrynum;
  if (fileInfo == NULL) {
    return FALSE;
  }
  memset(fileInfo, 0, sizeof(*fileInfo));
  fileInfo->cb.state = DVD_STATE_END;
  return FALSE;
}

BOOL DVDOpen(const char* fileName, DVDFileInfo* fileInfo) {
  char resolved[FH_DVD_PATH_BYTES];
  u32 size;
  if (!fh_resolve_path(fileName, resolved, sizeof(resolved)) || !fh_file_size(resolved, &size)) {
    fh_dvd_log("dvd_fs: %s not found", fileName != NULL ? fileName : "(null)");
    return FALSE;
  }
  memset(fileInfo, 0, sizeof(*fileInfo));
  fileInfo->length = size;
  fileInfo->startAddr = 0;
  fileInfo->cb.state = DVD_STATE_END;
  FhOpenFile* openFile = calloc(1, sizeof(*openFile));
  if (openFile == NULL) {
    return FALSE;
  }
  openFile->path = malloc(strlen(resolved) + 1);
  if (openFile->path == NULL) {
    free(openFile);
    return FALSE;
  }
  memcpy(openFile->path, resolved, strlen(resolved) + 1);
  fileInfo->cb.userData = openFile;
  return TRUE;
}

BOOL DVDClose(DVDFileInfo* fileInfo) {
  if (fileInfo == NULL) {
    return FALSE;
  }
  if (fileInfo->cb.userData != NULL) {
    FhOpenFile* openFile = (FhOpenFile*)fileInfo->cb.userData;
    if (openFile->handle != NULL) {
      fclose(openFile->handle);
    }
    free(openFile->path);
    free(openFile);
  }
  fileInfo->cb.userData = NULL;
  fileInfo->callback = NULL;
  fileInfo->cb.state = DVD_STATE_END;
  return TRUE;
}

static void fh_flush_callbacks(void);

static void fh_queue_callback(DVDFileInfo* fileInfo, DVDCallback callback, s32 result) {
  if (callback == NULL) {
    return;
  }
  if (sPendingCount >= FH_DVD_MAX_PENDING) {
    fh_flush_callbacks();
  }
  if (sPendingCount >= FH_DVD_MAX_PENDING) {
    memmove(&sPending[0], &sPending[1], sizeof(sPending[0]) * (FH_DVD_MAX_PENDING - 1));
    sPendingCount--;
  }
  sPending[sPendingCount].callback = callback;
  sPending[sPendingCount].fileInfo = fileInfo;
  sPending[sPendingCount].result = result;
  sPendingCount++;
}

static void fh_flush_callbacks(void) {
  if (sFlushing) {
    return;
  }
  sFlushing = 1;
  while (sPendingCount > 0) {
    FhPendingCallback pending = sPending[0];
    memmove(&sPending[0], &sPending[1], sizeof(sPending[0]) * (sPendingCount - 1));
    sPendingCount--;
    pending.callback(pending.result, pending.fileInfo);
  }
  sFlushing = 0;
}

static s32 fh_read_file(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset) {
  FILE* handle;
  s32 bytes;
  if (fileInfo == NULL || addr == NULL || length < 0 || offset < 0 || fileInfo->cb.userData == NULL) {
    return DVD_RESULT_FATAL_ERROR;
  }
  FhOpenFile* openFile = (FhOpenFile*)fileInfo->cb.userData;
  handle = openFile->handle;
  if (handle == NULL) {
    handle = fopen(openFile->path, "rb");
    if (handle == NULL) {
      return DVD_RESULT_FATAL_ERROR;
    }
    openFile->handle = handle;
  }
  if (fseek(handle, (long)offset, SEEK_SET) != 0) {
    return DVD_RESULT_FATAL_ERROR;
  }
  bytes = (s32)fread(addr, 1, (size_t)length, handle);
  if (bytes < length && ferror(handle)) {
    return DVD_RESULT_FATAL_ERROR;
  }
  return bytes;
}

BOOL DVDReadAsyncPrio(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset,
                      DVDCallback callback, s32 prio) {
  s32 result;
  (void)prio;
  if (fileInfo == NULL) {
    return FALSE;
  }
  result = fh_read_file(fileInfo, addr, length, offset);
  fileInfo->callback = callback;
  fileInfo->cb.command = DVD_COMMAND_READ;
  fileInfo->cb.offset = (u32)offset;
  fileInfo->cb.length = (u32)length;
  fileInfo->cb.addr = addr;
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
  (void)prio;
  if (fileInfo == NULL || offset < 0 || (u32)offset > fileInfo->length) {
    return FALSE;
  }
  fileInfo->callback = callback;
  fileInfo->cb.offset = (u32)offset;
  fileInfo->cb.state = DVD_STATE_END;
  fh_queue_callback(fileInfo, callback, 0);
  return TRUE;
}

s32 DVDSeekPrio(DVDFileInfo* fileInfo, s32 offset, s32 prio) {
  (void)prio;
  if (fileInfo == NULL || offset < 0 || (u32)offset > fileInfo->length) {
    return DVD_RESULT_FATAL_ERROR;
  }
  fileInfo->cb.offset = (u32)offset;
  fileInfo->cb.state = DVD_STATE_END;
  return DVD_RESULT_GOOD;
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) {
  fh_flush_callbacks();
  return block != NULL ? block->state : DVD_STATE_FATAL_ERROR;
}

s32 DVDGetFileInfoStatus(const DVDFileInfo* fileInfo) {
  return fileInfo != NULL ? fileInfo->cb.state : DVD_STATE_FATAL_ERROR;
}

static void fh_cancel_pending(const DVDCommandBlock* block) {
  u32 index = 0;
  while (index < sPendingCount) {
    if (block == NULL || (DVDCommandBlock*)sPending[index].fileInfo == block) {
      memmove(&sPending[index], &sPending[index + 1], sizeof(sPending[0]) * (sPendingCount - index - 1));
      sPendingCount--;
    } else {
      index++;
    }
  }
}

int DVDCancelAllAsync(DVDCBCallback callback) {
  fh_cancel_pending(NULL);
  if (callback != NULL) {
    callback(DVD_RESULT_CANCELED, NULL);
  }
  return TRUE;
}

s32 DVDCancelAll(void) {
  fh_cancel_pending(NULL);
  return DVD_RESULT_GOOD;
}

s32 DVDGetDriveStatus(void) {
  fh_flush_callbacks();
  return DVD_STATE_END;
}

BOOL DVDCheckDisk(void) {
  return sDataRoot[0] != '\0';
}

DVDDiskID* DVDGetCurrentDiskID(void) {
  return &sDiskId;
}

BOOL DVDSetAutoInvalidation(BOOL autoInval) {
  (void)autoInval;
  return TRUE;
}

BOOL DVDGetCurrentDir(char* path, u32 maxlen) {
  const char* value = "/";
  size_t length;
  if (path == NULL || maxlen == 0) {
    return FALSE;
  }
  length = strlen(value);
  if (length + 1 > maxlen) {
    return FALSE;
  }
  memcpy(path, value, length + 1);
  return TRUE;
}

BOOL DVDChangeDir(const char* dirName) {
  char resolved[FH_DVD_PATH_BYTES];
  if (!fh_resolve_path(dirName, resolved, sizeof(resolved)) || !fh_is_dir(resolved)) {
    return FALSE;
  }
  sCurrentDir = 1;
  return TRUE;
}

s32 DVDCancel(volatile DVDCommandBlock* block) {
  if (block == NULL) {
    return DVD_RESULT_FATAL_ERROR;
  }
  fh_cancel_pending((const DVDCommandBlock*)block);
  ((DVDCommandBlock*)block)->state = DVD_STATE_CANCELED;
  return DVD_RESULT_GOOD;
}

int DVDCancelAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  if (block == NULL) {
    return FALSE;
  }
  fh_cancel_pending(block);
  block->state = DVD_STATE_CANCELED;
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, block);
  }
  return TRUE;
}

int DVDCancelStreamAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  fh_cancel_pending(block);
  if (block != NULL) {
    block->state = DVD_STATE_CANCELED;
  }
  if (callback != NULL) {
    callback(DVD_RESULT_CANCELED, block);
  }
  return TRUE;
}

s32 DVDCancelStream(DVDCommandBlock* block) {
  fh_cancel_pending(block);
  if (block != NULL) {
    block->state = DVD_STATE_CANCELED;
  }
  return DVD_RESULT_GOOD;
}

BOOL DVDPrepareStreamAsync(DVDFileInfo* fileInfo, u32 length, u32 offset, DVDCallback callback) {
  if (fileInfo == NULL || fileInfo->cb.userData == NULL) {
    return FALSE;
  }
  if (length == 0) {
    length = offset < fileInfo->length ? fileInfo->length - offset : 0;
  }
  if (offset >= fileInfo->length || length > fileInfo->length - offset) {
    return FALSE;
  }
  fileInfo->callback = callback;
  fileInfo->cb.offset = offset;
  fileInfo->cb.length = length;
  fileInfo->cb.state = DVD_STATE_END;
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, fileInfo);
  }
  return TRUE;
}

int DVDGetStreamPlayAddrAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  if (block == NULL) {
    return FALSE;
  }
  if (callback != NULL) {
    callback((s32)AIGetStreamPlayState(), block);
  }
  return TRUE;
}

s32 DVDGetStreamPlayAddr(DVDCommandBlock* block) {
  (void)block;
  return (s32)AIGetStreamPlayState();
}

int DVDStopStreamAtEndAsync(DVDCommandBlock* block, DVDCBCallback callback) {
  if (block != NULL) {
    block->state = DVD_STATE_END;
  }
  if (callback != NULL) {
    callback(DVD_RESULT_GOOD, block);
  }
  return TRUE;
}

s32 DVDStopStreamAtEnd(DVDCommandBlock* block) {
  if (block != NULL) {
    block->state = DVD_STATE_END;
  }
  return DVD_RESULT_GOOD;
}
