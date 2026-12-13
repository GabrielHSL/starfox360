#include <stdint.h>
#include <string.h>

#include <dolphin/os.h>
#include <dolphin/ai.h>
#include <dolphin/ar.h>
#include <dolphin/arq.h>
#include <dolphin/card.h>
#include <dolphin/pad.h>
#include <dolphin/thp.h>
#include <dolphin/vi.h>
#include <musyx/debugger.h>
#include <xsdk/kernel.h>
#include <xsdk/log.h>

volatile OSHeapHandle __OSCurrHeap = -1;

#define FH_ARENA_BYTES (64u * 1024u * 1024u)
static u8 sArena[FH_ARENA_BYTES] __attribute__((aligned(32)));
static u8* sArenaLo = sArena;
static u8* sArenaHi = sArena + FH_ARENA_BYTES;
static u8* sHeapPos = sArena;
static u8* sHeapEnd = sArena + FH_ARENA_BYTES;
static u32 sRetraceCount;

void* OSGetArenaLo(void) { return sArenaLo; }
void* OSGetArenaHi(void) { return sArenaHi; }
void OSSetArenaLo(void* newLo) { sArenaLo = (u8*)newLo; }
void* OSInitAlloc(void* arenaStart, void* arenaEnd, int maxHeaps) {
  (void)maxHeaps;
  sHeapPos = (u8*)arenaStart;
  sHeapEnd = (u8*)arenaEnd;
  return arenaStart;
}
OSHeapHandle OSCreateHeap(void* start, void* end) {
  sHeapPos = (u8*)start;
  sHeapEnd = (u8*)end;
  return 0;
}
OSHeapHandle OSSetCurrentHeap(OSHeapHandle heap) {
  OSHeapHandle previous = __OSCurrHeap;
  __OSCurrHeap = heap;
  return previous;
}
void* OSAllocFromHeap(OSHeapHandle heap, u32 size) {
  u8* result;
  (void)heap;
  size = (size + 31u) & ~31u;
  if (sHeapPos + size > sHeapEnd) {
    return 0;
  }
  result = sHeapPos;
  sHeapPos += size;
  return result;
}

static BOOL sInterruptsEnabled = 1;
BOOL OSDisableInterrupts(void) {
  BOOL previous = sInterruptsEnabled;
  sInterruptsEnabled = 0;
  return previous;
}
BOOL OSEnableInterrupts(void) {
  BOOL previous = sInterruptsEnabled;
  sInterruptsEnabled = 1;
  return previous;
}
BOOL OSRestoreInterrupts(BOOL level) {
  BOOL previous = sInterruptsEnabled;
  sInterruptsEnabled = level;
  return previous;
}

void VIWaitForRetrace(void) {
  sRetraceCount++;
  xsdk_log_write("runtime: VI retrace %u", sRetraceCount);
}
u32 VIGetRetraceCount(void) { return sRetraceCount; }

OSTime OSGetTime(void) {
  uint64_t now = 0;
  KeQuerySystemTime(&now);
  return (OSTime)now;
}
OSTick OSGetTick(void) {
  uint64_t now = 0;
  KeQuerySystemTime(&now);
  return (OSTick)now;
}

void AIInit(u8* stack) {}
void AIInitDMA(uintptr_t start_addr, u32 length) {}
AIDCallback AIRegisterDMACallback(AIDCallback callback) { return 0; }
void AIReset(void) {}
void AISetDSPSampleRate(u32 rate) {}
void AISetStreamPlayState(u32 state) {}
void AISetStreamVolLeft(u8 vol) {}
void AISetStreamVolRight(u8 vol) {}
void AIStartDMA(void) {}
u32 ARInit(u32* stack_index_addr, u32 num_entries) { return 0; }
void ARQInit(void) {}
void ARQPostRequest(ARQRequest* task, u32 owner, u32 type, u32 priority, uintptr_t source, uintptr_t dest, u32 length,
                    ARQCallback callback) {}
s32 CARDCheck(s32 chan) { return 0; }
s32 CARDClose(CARDFileInfo* fileInfo) { return 0; }
s32 CARDCreate(s32 chan, const char* fileName, u32 size, CARDFileInfo* fileInfo) { return 0; }
s32 CARDDelete(s32 chan, const char* fileName) { return 0; }
s32 CARDFormat(s32 chan) { return 0; }
s32 CARDGetSerialNo(s32 chan, u64* serialNo) { return 0; }
s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStat* stat) { return 0; }
void CARDInit(const char* game, const char* maker) {}
s32 CARDMount(s32 chan, void* workArea, CARDCallback detachCallback) { return 0; }
s32 CARDOpen(s32 chan, const char* fileName, CARDFileInfo* fileInfo) { return 0; }
s32 CARDProbeEx(s32 chan, s32* memSize, s32* sectorSize) { return 0; }
s32 CARDRead(const CARDFileInfo*  fileInfo, void*  addr, s32 length, s32 offset) { return 0; }
void CARDSetCardImagePath(const char*, s32 chan) {}
void CARDSetLoadType(CARDFileType type) {}
s32 CARDSetStatus(s32 chan, s32 fileNo, const CARDStat*  stat) { return 0; }
s32 CARDUnmount(s32 chan) { return 0; }
s32 CARDWrite(const CARDFileInfo* fileInfo, const void* addr, s32 length, s32 offset) { return 0; }
uintptr_t fhAIGetDMAStartAddr(void) { return 0; }
int fhAIPrepareStream(void* fileInfo) { return 0; }
void fhControlsInit(void) {}
void fhControlsUpdate(void) {}
void fhMusyxConfigure(void) {}
void fhMusyxStartOutput(void) {}
void fhMusyxStopOutput(void) {}
void fhNoteMapLoaded(int mapId) {}
bool8 musyxDebuggerConsumeStepFrame(void) { return 0; }
bool8 musyxDebuggerIsPaused(void) { return 0; }
void musyxDebuggerRuntimeFrame(u32 deltaTime) {}
void musyxDebuggerRuntimeMacroStep(SYNTH_VOICE* voice, const MSTEP* step) {}
void musyxDebuggerRuntimeVoiceStart(SYNTH_VOICE* voice) {}
void musyxDebuggerRuntimeVoiceStop(SYNTH_VOICE* voice) {}
void musyxDebuggerSetPaused(bool8 paused) {}
u8 OSGetLanguage(void) { return 0; }
u32 OSGetProgressiveMode(void) { return 0; }
BOOL OSGetResetButtonState(void) { return 0; }
u32 OSGetResetCode() { return 0; }
u32 OSGetSoundMode(void) { return 0; }
void OSInit(void) {
  xsdk_log_write("runtime: OSInit arena 64 MiB, heap at %p", sArenaLo);
}
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu) {}
OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler) { return 0; }
void OSSetProgressiveMode(u32 on) {}
void OSSetSaveRegion(void* start, void* end) {}
void OSSetSoundMode(u32 mode) {}
void PADClamp(PADStatus* status) {}
void PADControlMotor(u32 chan, u32 cmd) {
  INPUT_VIBRATION vibration;
  memset(&vibration, 0, sizeof(vibration));
  if ((cmd & 1u) == 0) {
    vibration.left_motor_speed = 65535;
  }
  if ((cmd & 2u) == 0) {
    vibration.right_motor_speed = 65535;
  }
  (void)XamInputSetState((uint32_t)chan, 0, &vibration);
}
PADKeyButtonBinding* PADGetKeyButtonBindings(u32 port, u32* buttonCount) { return 0; }
BOOL PADInit() {
  INPUT_STATE state;
  uint32_t result = XamInputGetState(0, 0, &state);
  xsdk_log_write("runtime: PADInit XamInputGetState 0x%08X", (unsigned)result);
  return result == ERROR_SUCCESS ? TRUE : FALSE;
}
u32 PADRead(PADStatus* status) {
  INPUT_STATE state;
  uint32_t result;
  u16 button = 0;
  if (status == NULL) {
    return 0;
  }
  memset(status, 0, sizeof(*status));
  result = XamInputGetState(0, 0, &state);
  if (result != ERROR_SUCCESS) {
    status->err = -1;
    return 0;
  }
  if (state.gamepad.buttons & INPUT_GAMEPAD_DPAD_UP) button |= PAD_BUTTON_UP;
  if (state.gamepad.buttons & INPUT_GAMEPAD_DPAD_DOWN) button |= PAD_BUTTON_DOWN;
  if (state.gamepad.buttons & INPUT_GAMEPAD_DPAD_LEFT) button |= PAD_BUTTON_LEFT;
  if (state.gamepad.buttons & INPUT_GAMEPAD_DPAD_RIGHT) button |= PAD_BUTTON_RIGHT;
  if (state.gamepad.buttons & INPUT_GAMEPAD_A) button |= PAD_BUTTON_A;
  if (state.gamepad.buttons & INPUT_GAMEPAD_B) button |= PAD_BUTTON_B;
  if (state.gamepad.buttons & INPUT_GAMEPAD_X) button |= PAD_BUTTON_X;
  if (state.gamepad.buttons & INPUT_GAMEPAD_Y) button |= PAD_BUTTON_Y;
  if (state.gamepad.buttons & INPUT_GAMEPAD_START) button |= PAD_BUTTON_START;
  if (state.gamepad.buttons & INPUT_GAMEPAD_BACK) button |= PAD_BUTTON_BACK;
  if (state.gamepad.buttons & INPUT_GAMEPAD_LEFT_SHOULDER) button |= PAD_TRIGGER_L;
  if (state.gamepad.buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) button |= PAD_TRIGGER_R;
  status->button = button;
  status->stickX = (s8)(state.gamepad.thumb_lx >> 8);
  status->stickY = (s8)(state.gamepad.thumb_ly >> 8);
  status->substickX = (s8)(state.gamepad.thumb_rx >> 8);
  status->substickY = (s8)(state.gamepad.thumb_ry >> 8);
  status->triggerLeft = state.gamepad.left_trigger;
  status->triggerRight = state.gamepad.right_trigger;
  status->err = 0;
  return PAD_CHAN0_BIT;
}
BOOL PADRecalibrate(u32 mask) { return 0; }
BOOL PADReset(u32 mask) { return 0; }
BOOL PADSetKeyAxisBindings(u32 port, PADKeyAxisBinding bindings[PAD_BUTTON_COUNT]) { return 0; }
void PADSetKeyboardActive(u32 port, BOOL active) {}
BOOL PADSetKeyButtonBindings(u32 port, PADKeyButtonBinding bindings[PAD_BUTTON_COUNT]) { return 0; }
u32 THPAudioDecode(s16* audioBuffer, const u8* audioFrame, s32 flag) { return 0; }
BOOL THPInit(void) { return 0; }
s32 THPVideoDecode(const void* file, void* tileY, void* tileU, void* tileV, void* work) { return 0; }
void VIConfigure(const GXRenderModeObj *rm) {}
void VIFlush(void) {}
u32 VIGetDTVStatus(void) { return 0; }
u32 VIGetNextField(void) { return 0; }
u32 VIGetTvFormat(void) { return 0; }
void VIInit(void) {
  xsdk_log_write("runtime: VIInit retrace stub");
}
void VISetBlack(BOOL black) {}
void VISetNextFrameBuffer(void *fb) {}
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback cb) { return 0; }
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback cb) { return 0; }
