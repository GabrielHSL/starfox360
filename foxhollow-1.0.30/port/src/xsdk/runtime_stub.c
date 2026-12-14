#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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
#include <musyx/pc.h>
#include "foxhollow_autosave.h"
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/present.h>

volatile OSHeapHandle __OSCurrHeap = -1;

void fhGXCompleteFrame(void);
#ifdef FOXHOLLOW_AURORA_GX
void aurora_capture_frame(const char* path);
int aurora_begin_frame(void);
void aurora_end_frame(void);
u32 fhGXAuroraSyncConsumed(void);
static int sAuroraFrameOpen;
static int sAuroraFrameRetraces;
enum { FH_AURORA_FRAME_MAX_RETRACES = 30 };
static u64 sAuroraEndTotalNs;
static u64 sAuroraEndMaxNs;
static u64 sAuroraBeginTotalNs;
static u64 sAuroraBeginMaxNs;
static u32 sAuroraPresents;
static u32 sAuroraForcedPresents;
extern unsigned long long aurora_gpu_take_busy_ns(void) __attribute__((weak));
extern unsigned long long aurora_render_take_busy_ns(void) __attribute__((weak));
extern unsigned long long aurora_fifo_take_busy_ns(void) __attribute__((weak));
extern unsigned long long aurora_vulkan4xenon_take_acquire_ns(void) __attribute__((weak));
static u64 fhNowNs(void) {
  uint64_t now = 0;
  KeQuerySystemTime(&now);
  return (u64)(now * 100ull);
}
#endif

#define FH_ARENA_BYTES (128u * 1024u * 1024u)
static u8* sArena;
static u8* sArenaLo;
static u8* sArenaHi;
enum { FH_MAX_HEAPS = 8 };
typedef struct {
  u8* pos;
  u8* end;
  u8* base;
  u8* lastPtr;
  u32 lastSize;
  int valid;
} FhHeap;
static FhHeap sHeaps[FH_MAX_HEAPS];
static u32 sHeapPeakBytes;
static u32 sRetraceCount;
static VIRetraceCallback sPreRetraceCallback;
static VIRetraceCallback sPostRetraceCallback;

enum {
  FH_XAUDIO_RATE = 48000,
  FH_XAUDIO_CHANNELS = 6,
  FH_XAUDIO_FRAME_SAMPLES = 256,
};

static RTL_CRITICAL_SECTION sMusyxLock;
static int sMusyxLockInitialized;
static int sMusyxReady;
static uint32_t sMusyxDriver;
static s16 sMusyxPcm[FH_XAUDIO_CHANNELS * FH_XAUDIO_FRAME_SAMPLES];
static float *sMusyxFrame;

static void fhAIStreamMix(float* frame);
static void fhAIDmaMix(float* frame);
static void fhMusyxDmaCallback(void);
static int sAIDmaEnabled;
static uintptr_t sAIDmaStartAddr;
static u32 sAIStreamPlayState;
static u32 sAudioCallbacks;
static u32 sAudioWindowCallbacks;
static u32 sAudioPeak;
static int64_t sAudioSum;

static void fhMusyxEnter(void) { RtlEnterCriticalSection(&sMusyxLock); }
static void fhMusyxLeave(void) { RtlLeaveCriticalSection(&sMusyxLock); }

static void fhMusyxRenderFrame(const uint32_t *context) {
  uint32_t driver = __atomic_load_n(&sMusyxDriver, __ATOMIC_ACQUIRE);
  (void)context;
  if (!driver) {
    return;
  }
  memset(sMusyxPcm, 0, sizeof(sMusyxPcm));
  if (sndPCRender(sMusyxPcm, FH_XAUDIO_FRAME_SAMPLES)) {
    for (uint32_t sample = 0; sample < FH_XAUDIO_FRAME_SAMPLES; sample++) {
      for (uint32_t channel = 0; channel < FH_XAUDIO_CHANNELS; channel++) {
        sMusyxFrame[channel * FH_XAUDIO_FRAME_SAMPLES + sample] =
            (float)sMusyxPcm[sample * FH_XAUDIO_CHANNELS + channel] / 32768.0f;
      }
    }
  } else {
    memset(sMusyxFrame, 0, FH_XAUDIO_CHANNELS * FH_XAUDIO_FRAME_SAMPLES * sizeof(float));
  }
  fhAIStreamMix(sMusyxFrame);
  fhAIDmaMix(sMusyxFrame);
  (void)XAudioSubmitRenderDriverFrame(driver, sMusyxFrame);
  {
    u32 peak = 0;
    for (uint32_t i = 0; i < FH_XAUDIO_FRAME_SAMPLES; i++) {
      const float value = sMusyxFrame[i];
      const u32 magnitude = (u32)(value < 0.0f ? -value * 32768.0f : value * 32768.0f);
      if (magnitude > peak) peak = magnitude;
      sAudioSum += (int64_t)(value * 32768.0f);
    }
    if (peak > sAudioPeak) sAudioPeak = peak;
    sAudioCallbacks++;
    sAudioWindowCallbacks++;
  }
}

void* OSGetArenaLo(void) { return sArenaLo; }
void* OSGetArenaHi(void) { return sArenaHi; }
void OSSetArenaLo(void* newLo) { sArenaLo = (u8*)newLo; }
static FhHeap* fhHeapAt(OSHeapHandle heap) {
  if (heap < 0 || heap >= FH_MAX_HEAPS || !sHeaps[heap].valid) {
    return NULL;
  }
  return &sHeaps[heap];
}

void* OSInitAlloc(void* arenaStart, void* arenaEnd, int maxHeaps) {
  (void)maxHeaps;
  memset(sHeaps, 0, sizeof(sHeaps));
  sHeaps[0].pos = (u8*)arenaStart;
  sHeaps[0].end = (u8*)arenaEnd;
  sHeaps[0].base = (u8*)arenaStart;
  sHeaps[0].valid = 1;
  return arenaStart;
}
OSHeapHandle OSCreateHeap(void* start, void* end) {
  if (start == NULL || end == NULL || (u8*)end < (u8*)start) {
    return -1;
  }
  for (int i = 0; i < FH_MAX_HEAPS; i++) {
    if (!sHeaps[i].valid) {
      sHeaps[i].pos = (u8*)start;
      sHeaps[i].end = (u8*)end;
      sHeaps[i].base = (u8*)start;
      sHeaps[i].lastPtr = NULL;
      sHeaps[i].lastSize = 0;
      sHeaps[i].valid = 1;
      return i;
    }
  }
  return -1;
}
void OSDestroyHeap(OSHeapHandle heap) {
  FhHeap* fhHeap = fhHeapAt(heap);
  if (fhHeap != NULL) {
    memset(fhHeap, 0, sizeof(*fhHeap));
  }
  if (__OSCurrHeap == heap) {
    __OSCurrHeap = -1;
  }
}
void OSAddToHeap(OSHeapHandle heap, void* start, void* end) {
  FhHeap* fhHeap = fhHeapAt(heap);
  if (fhHeap != NULL && (u8*)start == fhHeap->end && (u8*)end > fhHeap->end) {
    fhHeap->end = (u8*)end;
  }
}
s32 OSCheckHeap(OSHeapHandle heap) { return fhHeapAt(heap) != NULL ? 1 : 0; }
u32 OSReferentSize(void* ptr) {
  for (int i = 0; i < FH_MAX_HEAPS; i++) {
    if (sHeaps[i].valid && sHeaps[i].lastPtr == (u8*)ptr) {
      return sHeaps[i].lastSize;
    }
  }
  return 0;
}
void OSFreeToHeap(OSHeapHandle heap, void* ptr) {
  FhHeap* fhHeap = fhHeapAt(heap);
  if (fhHeap != NULL && ptr != NULL && (u8*)ptr == fhHeap->lastPtr) {
    fhHeap->pos = (u8*)ptr;
    fhHeap->lastPtr = NULL;
    fhHeap->lastSize = 0;
  }
}
void* OSAllocFixed(void* rstart, void* rend) {
  u8* start = (u8*)(((uintptr_t)rstart + 31u) & ~(uintptr_t)31u);
  if (start < sArenaLo || rend == NULL || (u8*)rend < start || (u8*)rend > sArenaHi) {
    return NULL;
  }
  sArenaLo = (u8*)(((uintptr_t)rend + 31u) & ~(uintptr_t)31u);
  return start;
}
OSHeapHandle OSSetCurrentHeap(OSHeapHandle heap) {
  OSHeapHandle previous = __OSCurrHeap;
  __OSCurrHeap = heap;
  return previous;
}
void* OSAllocFromHeap(OSHeapHandle heap, u32 size) {
  FhHeap* fhHeap = fhHeapAt(heap < 0 ? 0 : heap);
  u8* result;
  if (fhHeap == NULL || size > 0xffffffe0u) {
    return 0;
  }
  size = (size + 31u) & ~31u;
  if (size > (u32)(fhHeap->end - fhHeap->pos)) {
    static u32 sAllocFailures;
    sAllocFailures++;
    if (sAllocFailures <= 3 || (sAllocFailures % 1000u) == 0) {
      xsdk_log_write("runtime: heap %d alloc failed size=%u remaining=%u count=%u", (int)heap, (unsigned)size,
                     (unsigned)(fhHeap->end - fhHeap->pos), (unsigned)sAllocFailures);
    }
    return 0;
  }
  result = fhHeap->pos;
  fhHeap->pos += size;
  if (fhHeap->base != NULL && (u32)(fhHeap->pos - fhHeap->base) > sHeapPeakBytes) {
    sHeapPeakBytes = (u32)(fhHeap->pos - fhHeap->base);
  }
  fhHeap->lastPtr = result;
  fhHeap->lastSize = size;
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

static void fhPollGuideExit(void) {
  for (u32 port = 0; port < PAD_CHANMAX; port++) {
    INPUT_STATE state;
    if (XamInputGetState(port, 0, &state) == ERROR_SUCCESS &&
        (state.gamepad.buttons & INPUT_GAMEPAD_GUIDE) != 0) {
      xsdk_log_write("input: guide button on port %u, exiting title", (unsigned)port);
      ExTerminateThread(0);
    }
  }
}

void VIWaitForRetrace(void) {
  XsdkPresentStats stats;
  const int64_t interval = -10000;
#ifdef FOXHOLLOW_AURORA_GX
  const u32 syncAtEntry = fhGXAuroraSyncConsumed();
#endif

  do {
    xsdk_present_stats(&stats);
    if (stats.vblanks != sRetraceCount) {
      break;
    }
    fhPollGuideExit();
    (void)KeDelayExecutionThread(0, 0, &interval);
  } while (1);

  while (sRetraceCount != stats.vblanks) {
    sRetraceCount++;
    if (sPreRetraceCallback) {
      sPreRetraceCallback(sRetraceCount);
    }
    if (sPostRetraceCallback) {
      sPostRetraceCallback(sRetraceCount);
    }
    fhGXCompleteFrame();
  }
#ifdef FOXHOLLOW_AURORA_GX
  if (sRetraceCount % 600 == 0) {
    static char sCapturePath[64];
    (void)snprintf(sCapturePath, sizeof(sCapturePath), "game:\\frame_%u.ppm", (unsigned)sRetraceCount);
    aurora_capture_frame(sCapturePath);
    xsdk_log_write("vi: aurora frame capture requested: %s", sCapturePath);
  }
#endif
  if (sRetraceCount % 600 == 0) {
    xsdk_log_write("vi: retrace %u heartbeat heap-peak=%u KiB arena-used=%u KiB flips=%u missed=%u audio-cb=%u "
                   "dma %d dma-addr %08X stream-state %u peak %u mean %d",
                   (unsigned)sRetraceCount, (unsigned)(sHeapPeakBytes / 1024u),
                   (unsigned)((sArenaLo - sArena) / 1024u), (unsigned)stats.flips, (unsigned)stats.missed,
                   (unsigned)sAudioCallbacks, sAIDmaEnabled, (unsigned)sAIDmaStartAddr,
                   (unsigned)sAIStreamPlayState, (unsigned)sAudioPeak,
                   sAudioWindowCallbacks ? (int)(sAudioSum / (int64_t)(sAudioWindowCallbacks * FH_XAUDIO_FRAME_SAMPLES))
                                         : 0);
    sAudioPeak = 0;
    sAudioSum = 0;
    sAudioWindowCallbacks = 0;
#ifdef FOXHOLLOW_AURORA_GX
    xsdk_log_write("vi: aurora presents=%u forced=%u end avg=%u us max=%u us begin avg=%u us max=%u us",
                   (unsigned)sAuroraPresents, (unsigned)sAuroraForcedPresents,
                   (unsigned)(sAuroraPresents ? sAuroraEndTotalNs / sAuroraPresents / 1000u : 0u),
                   (unsigned)(sAuroraEndMaxNs / 1000u),
                   (unsigned)(sAuroraPresents ? sAuroraBeginTotalNs / sAuroraPresents / 1000u : 0u),
                   (unsigned)(sAuroraBeginMaxNs / 1000u));
    if (aurora_gpu_take_busy_ns && aurora_render_take_busy_ns && aurora_fifo_take_busy_ns &&
        aurora_vulkan4xenon_take_acquire_ns) {
      const u32 per = sAuroraPresents ? sAuroraPresents : 1u;
      xsdk_log_write("vi: aurora busy gpu=%u us render=%u us fifo=%u us acquire=%u us per present",
                     (unsigned)(aurora_gpu_take_busy_ns() / per / 1000ull),
                     (unsigned)(aurora_render_take_busy_ns() / per / 1000ull),
                     (unsigned)(aurora_fifo_take_busy_ns() / per / 1000ull),
                     (unsigned)(aurora_vulkan4xenon_take_acquire_ns() / per / 1000ull));
    }
    sAuroraPresents = 0;
    sAuroraForcedPresents = 0;
    sAuroraEndTotalNs = 0;
    sAuroraEndMaxNs = 0;
    sAuroraBeginTotalNs = 0;
    sAuroraBeginMaxNs = 0;
#endif
  }
#ifdef FOXHOLLOW_AURORA_GX
  const int completed = fhGXAuroraSyncConsumed() != syncAtEntry;
  if (sAuroraFrameOpen) {
    sAuroraFrameRetraces++;
  }
  if (sAuroraFrameOpen && (completed || sAuroraFrameRetraces >= FH_AURORA_FRAME_MAX_RETRACES)) {
    if (!completed) {
      xsdk_log_write("vi: aurora frame force-present after %d retraces without draw-sync",
                     sAuroraFrameRetraces);
      sAuroraForcedPresents++;
    }
    {
      const u64 t0 = fhNowNs();
      aurora_end_frame();
      const u64 dt = fhNowNs() - t0;
      sAuroraEndTotalNs += dt;
      if (dt > sAuroraEndMaxNs) {
        sAuroraEndMaxNs = dt;
      }
      sAuroraPresents++;
    }
    sAuroraFrameOpen = 0;
    sAuroraFrameRetraces = 0;
  }
  if (!sAuroraFrameOpen) {
    const u64 t0 = fhNowNs();
    while (!aurora_begin_frame()) {
      const int64_t delay = -10000;
      fhPollGuideExit();
      (void)KeDelayExecutionThread(0, 0, &delay);
    }
    {
      const u64 dt = fhNowNs() - t0;
      sAuroraBeginTotalNs += dt;
      if (dt > sAuroraBeginMaxNs) {
        sAuroraBeginMaxNs = dt;
      }
    }
    sAuroraFrameOpen = 1;
  }
#endif
  fhAutosaveUpdate();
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

static uintptr_t sAIDmaStartAddr;
static u32 sAIDmaLength;
static int sAIDmaEnabled;
static AIDCallback sAIDmaCallback;
static u32 sAIStreamPlayState;
static u8 sAIStreamVolLeft;
static u8 sAIStreamVolRight;
static u32 sAIDspSampleRate;

void AIInit(u8* stack) { (void)stack; }
void AIInitDMA(uintptr_t start_addr, u32 length) {
  sAIDmaStartAddr = start_addr;
  sAIDmaLength = length;
}
AIDCallback AIRegisterDMACallback(AIDCallback callback) {
  AIDCallback previous = sAIDmaCallback;
  sAIDmaCallback = callback;
  return previous;
}
void AIReset(void) {
  sAIDmaEnabled = 0;
  sAIStreamPlayState = AI_STREAM_STOP;
}
void AISetDSPSampleRate(u32 rate) { sAIDspSampleRate = rate; }
u32 AIGetDSPSampleRate(void) { return sAIDspSampleRate; }
void AISetStreamPlayState(u32 state) { sAIStreamPlayState = state; }
u32 AIGetStreamPlayState(void) { return sAIStreamPlayState; }
void AISetStreamVolLeft(u8 vol) { sAIStreamVolLeft = vol; }
u8 AIGetStreamVolLeft(void) { return sAIStreamVolLeft; }
void AISetStreamVolRight(u8 vol) { sAIStreamVolRight = vol; }
u8 AIGetStreamVolRight(void) { return sAIStreamVolRight; }
void AIStartDMA(void) { sAIDmaEnabled = 1; }
void AIStopDMA(void) { sAIDmaEnabled = 0; }
BOOL AIGetDMAEnableFlag(void) { return sAIDmaEnabled ? TRUE : FALSE; }
u32 AIGetDMAStartAddr(void) { return (u32)sAIDmaStartAddr; }
u32 AIGetDMALength(void) { return sAIDmaLength; }
u32 AIGetDMABytesLeft(void) { return sAIDmaEnabled ? sAIDmaLength : 0; }

static u8* sAIStreamData;
static u32 sAIStreamLength;
static u32 sAIStreamOffset;
static s32 sAIStreamHistLeft1;
static s32 sAIStreamHistLeft2;
static s32 sAIStreamHistRight1;
static s32 sAIStreamHistRight2;
static s16 sAIStreamBlockPcm[28 * 2];
static u32 sAIStreamBlockPos = 28;
static u32 sAIStreamSampleCount;
static u32 sAIStreamTrigger;
static AISCallback sAIStreamCallback;

AISCallback AIRegisterStreamCallback(AISCallback callback) {
  AISCallback previous = sAIStreamCallback;
  sAIStreamCallback = callback;
  return previous;
}
void AISetStreamTrigger(u32 trigger) { sAIStreamTrigger = trigger; }
u32 AIGetStreamTrigger(void) { return sAIStreamTrigger; }
u32 AIGetStreamSampleCount(void) { return sAIStreamSampleCount; }

static s16 fhAIDecodeSample(s32 bits, s32 predictorScale, s32* hist1, s32* hist2) {
  s32 hist;
  s32 sample;
  switch (predictorScale >> 4) {
  case 1:
    hist = *hist1 * 0x3c;
    break;
  case 2:
    hist = (*hist1 * 0x73) - (*hist2 * 0x34);
    break;
  case 3:
    hist = (*hist1 * 0x62) - (*hist2 * 0x37);
    break;
  default:
    hist = 0;
    break;
  }
  hist += 0x20;
  hist >>= 6;
  if (hist > 0x1fffff) hist = 0x1fffff;
  if (hist < -0x200000) hist = -0x200000;
  sample = (((s16)(bits << 12) >> (predictorScale & 0xf)) << 6) + hist;
  *hist2 = *hist1;
  *hist1 = sample;
  sample >>= 6;
  if (sample > 0x7fff) sample = 0x7fff;
  if (sample < -0x8000) sample = -0x8000;
  return (s16)sample;
}

static void fhAIStreamMix(float* frame) {
  u32 produced = 0;
  if (sAIStreamData == NULL || sAIStreamPlayState != AI_STREAM_START) {
    return;
  }
  while (produced < FH_XAUDIO_FRAME_SAMPLES) {
    float* leftOut;
    float* rightOut;
    float leftMixed;
    float rightMixed;
    if (sAIStreamBlockPos >= 28) {
      const u8* block;
      if (sAIStreamOffset + 32 > sAIStreamLength) {
        sAIStreamPlayState = AI_STREAM_STOP;
        return;
      }
      block = sAIStreamData + sAIStreamOffset;
      for (u32 i = 0; i < 28; i++) {
        const u8 sample = block[i + 4];
        sAIStreamBlockPcm[i * 2] = fhAIDecodeSample(sample & 0xf, block[0], &sAIStreamHistLeft1,
                                                    &sAIStreamHistLeft2);
        sAIStreamBlockPcm[i * 2 + 1] = fhAIDecodeSample(sample >> 4, block[1], &sAIStreamHistRight1,
                                                        &sAIStreamHistRight2);
      }
      sAIStreamOffset += 32;
      sAIStreamSampleCount += 28;
      sAIStreamBlockPos = 0;
      if (sAIStreamCallback != NULL && sAIStreamTrigger != 0 &&
          sAIStreamSampleCount >= sAIStreamTrigger) {
        sAIStreamCallback(sAIStreamSampleCount);
      }
    }
    leftOut = &frame[produced];
    rightOut = &frame[FH_XAUDIO_FRAME_SAMPLES + produced];
    leftMixed = *leftOut + (float)(sAIStreamBlockPcm[sAIStreamBlockPos * 2] * (s32)sAIStreamVolLeft / 255) / 32768.0f;
    rightMixed = *rightOut + (float)(sAIStreamBlockPcm[sAIStreamBlockPos * 2 + 1] * (s32)sAIStreamVolRight / 255) / 32768.0f;
    *leftOut = leftMixed > 1.0f ? 1.0f : leftMixed < -1.0f ? -1.0f : leftMixed;
    *rightOut = rightMixed > 1.0f ? 1.0f : rightMixed < -1.0f ? -1.0f : rightMixed;
    sAIStreamBlockPos++;
    produced++;
  }
}

static uintptr_t sAIDmaActiveAddr;
static u32 sAIDmaActiveLength;
static float sAIDmaResamplePos;

static void fhAIDmaMix(float* frame) {
  u32 produced = 0;
  u32 refills = 0;
  if (!sAIDmaEnabled || sAIDmaCallback == NULL || sAIDmaCallback == fhMusyxDmaCallback) {
    return;
  }
  while (produced < FH_XAUDIO_FRAME_SAMPLES) {
    const s16* samples = (const s16*)sAIDmaActiveAddr;
    const u32 frames = sAIDmaActiveLength / 4;
    float* leftOut;
    float* rightOut;
    float leftValue;
    float rightValue;
    float leftMixed;
    float rightMixed;
    if (sAIDmaActiveAddr == 0 || sAIDmaResamplePos >= (float)frames) {
      if (refills >= 4) {
        return;
      }
      refills++;
      const uintptr_t prevAddr = sAIDmaStartAddr;
      const u32 prevLength = sAIDmaLength;
      sAIDmaCallback();
      if (!sAIDmaEnabled) {
        return;
      }
      if (sAIDmaStartAddr == prevAddr && sAIDmaLength == prevLength) {
        static u32 sUnderruns;
        if (++sUnderruns <= 8 || sUnderruns % 600 == 0) {
          xsdk_log_write("audio: DMA underrun %u (callback refilled nothing, addr %08X len %u)",
                         (unsigned)sUnderruns, (unsigned)sAIDmaStartAddr, (unsigned)sAIDmaLength);
        }
        return;
      }
      sAIDmaActiveAddr = sAIDmaStartAddr;
      sAIDmaActiveLength = sAIDmaLength;
      sAIDmaResamplePos = 0.0f;
      continue;
    }
    {
      const u32 index = (u32)sAIDmaResamplePos;
      const float frac = sAIDmaResamplePos - (float)index;
      leftValue = (float)samples[index * 2];
      rightValue = (float)samples[index * 2 + 1];
      if (index + 1 < frames && frac > 0.0f) {
        leftValue += ((float)samples[index * 2 + 2] - leftValue) * frac;
        rightValue += ((float)samples[index * 2 + 3] - rightValue) * frac;
      }
    }
    leftOut = &frame[produced];
    rightOut = &frame[FH_XAUDIO_FRAME_SAMPLES + produced];
    leftMixed = *leftOut + leftValue / 32768.0f;
    rightMixed = *rightOut + rightValue / 32768.0f;
    *leftOut = leftMixed > 1.0f ? 1.0f : leftMixed < -1.0f ? -1.0f : leftMixed;
    *rightOut = rightMixed > 1.0f ? 1.0f : rightMixed < -1.0f ? -1.0f : rightMixed;
    sAIDmaResamplePos += 2.0f / 3.0f;
    produced++;
  }
}
static u8* sAram;

static u8* fhAramEnsure(void) {
  if (sAram == NULL) {
    void* raw = malloc(0x1000000u + 32u);
    if (raw != NULL) {
      sAram = (u8*)(((uintptr_t)raw + 31u) & ~(uintptr_t)31u);
      memset(sAram, 0, 0x1000000u);
    }
  }
  return sAram;
}

u8* fhAramBase(void) { return fhAramEnsure(); }

u32 ARInit(u32* stack_index_addr, u32 num_entries) {
  (void)stack_index_addr;
  (void)num_entries;
  return fhAramEnsure() != NULL ? 1 : 0;
}
void ARQInit(void) { (void)fhAramEnsure(); }
void ARQPostRequest(ARQRequest* task, u32 owner, u32 type, u32 priority, uintptr_t source, uintptr_t dest, u32 length,
                    ARQCallback callback) {
  u8* aram = fhAramEnsure();
  if (task != NULL) {
    task->next = NULL;
    task->owner = owner;
    task->type = type;
    task->priority = priority;
    task->source = (u32)source;
    task->dest = (u32)dest;
    task->length = length;
    task->callback = callback;
  }
  if (aram != NULL) {
    if (type == 0 && dest + (uintptr_t)length <= 0x1000000u) {
      memcpy(aram + dest, (const void*)source, length);
    } else if (type == 1 && source + (uintptr_t)length <= 0x1000000u) {
      memcpy((void*)dest, aram + source, length);
    }
  }
  if (callback != NULL) {
    callback((uintptr_t)task);
  }
}
enum {
  FH_CARD_CHANNELS = 2,
  FH_CARD_OPEN_FILES = 8,
  FH_CARD_MAX_FILE_BYTES = 16 * 1024 * 1024,
  FH_CARD_PATH_BYTES = 128,
};

typedef struct {
  FILE* stream;
  s32 chan;
  char name[CARD_FILENAME_MAX];
} FhCardOpenFile;

static FhCardOpenFile sCardOpenFiles[FH_CARD_OPEN_FILES];
static u32 sCardMountedMask;
static u8 sCardGameName[4] = {'G', 'S', 'A', 'E'};
static u8 sCardCompany[2] = {'0', '1'};

static s32 fhCardPath(s32 chan, const char* name, char path[FH_CARD_PATH_BYTES]) {
  size_t length = 0;
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  if (!name) return CARD_RESULT_ENCODING;
  while (length < CARD_FILENAME_MAX && name[length]) length++;
  if (length == 0) return CARD_RESULT_ENCODING;
  if (length >= CARD_FILENAME_MAX) return CARD_RESULT_NAMETOOLONG;
  if ((length == 1 && name[0] == '.') || (length == 2 && name[0] == '.' && name[1] == '.')) {
    return CARD_RESULT_ENCODING;
  }
  for (size_t i = 0; i < length; i++) {
    const char c = name[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
          c == '_' || c == '-' || c == '.')) {
      return CARD_RESULT_ENCODING;
    }
  }
  const int pathLength = snprintf(path, FH_CARD_PATH_BYTES, "game:\\saves\\%s", name);
  if (pathLength < 0 || pathLength >= FH_CARD_PATH_BYTES) return CARD_RESULT_NAMETOOLONG;
  return CARD_RESULT_READY;
}

static FhCardOpenFile* fhCardOpenFile(s32 chan, s32 fileNo) {
  if (fileNo <= 0 || fileNo > FH_CARD_OPEN_FILES) return 0;
  FhCardOpenFile* openFile = &sCardOpenFiles[fileNo - 1];
  return openFile->stream && openFile->chan == chan ? openFile : 0;
}

static s32 fhCardTrackFile(s32 chan, const char* name, FILE* stream, s32 length, CARDFileInfo* fileInfo) {
  for (s32 index = 0; index < FH_CARD_OPEN_FILES; index++) {
    FhCardOpenFile* openFile = &sCardOpenFiles[index];
    if (openFile->stream) continue;
    openFile->stream = stream;
    openFile->chan = chan;
    memcpy(openFile->name, name, strlen(name) + 1);
    fileInfo->chan = chan;
    fileInfo->fileNo = index + 1;
    fileInfo->offset = 0;
    fileInfo->length = length;
    fileInfo->iBlock = 0;
    return CARD_RESULT_READY;
  }
  return CARD_RESULT_LIMIT;
}

s32 CARDCheck(s32 chan) {
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  return (sCardMountedMask & (1u << chan)) ? CARD_RESULT_READY : CARD_RESULT_NOCARD;
}

s32 CARDClose(CARDFileInfo* fileInfo) {
  FhCardOpenFile* openFile;
  if (!fileInfo || !(openFile = fhCardOpenFile(fileInfo->chan, fileInfo->fileNo))) return CARD_RESULT_NOFILE;
  FILE* stream = openFile->stream;
  memset(openFile, 0, sizeof(*openFile));
  return fclose(stream) == 0 ? CARD_RESULT_READY : CARD_RESULT_IOERROR;
}

s32 CARDCreate(s32 chan, const char* fileName, u32 size, CARDFileInfo* fileInfo) {
  char path[FH_CARD_PATH_BYTES];
  FILE* stream;
  s32 result;
  u32 remaining = size;
  static const u8 zeros[512];
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  if (!(sCardMountedMask & (1u << chan))) return CARD_RESULT_NOCARD;
  if (!fileInfo) return CARD_RESULT_ENCODING;
  if (size > FH_CARD_MAX_FILE_BYTES) return CARD_RESULT_INSSPACE;
  result = fhCardPath(chan, fileName, path);
  if (result != CARD_RESULT_READY) return result;
  stream = fopen(path, "rb");
  if (stream) {
    fclose(stream);
    return CARD_RESULT_EXIST;
  }
  stream = fopen(path, "wb+");
  if (!stream) return CARD_RESULT_IOERROR;
  while (remaining) {
    const size_t count = remaining < sizeof(zeros) ? remaining : sizeof(zeros);
    if (fwrite(zeros, 1, count, stream) != count) {
      fclose(stream);
      remove(path);
      return CARD_RESULT_IOERROR;
    }
    remaining -= (u32)count;
  }
  if (fflush(stream) != 0 || fseek(stream, 0, SEEK_SET) != 0) {
    fclose(stream);
    remove(path);
    return CARD_RESULT_IOERROR;
  }
  result = fhCardTrackFile(chan, fileName, stream, (s32)size, fileInfo);
  if (result != CARD_RESULT_READY) {
    fclose(stream);
    remove(path);
  }
  return result;
}

s32 CARDDelete(s32 chan, const char* fileName) {
  char path[FH_CARD_PATH_BYTES];
  s32 result;
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  if (!(sCardMountedMask & (1u << chan))) return CARD_RESULT_NOCARD;
  result = fhCardPath(chan, fileName, path);
  if (result != CARD_RESULT_READY) return result;
  if (remove(path) == 0) return CARD_RESULT_READY;
  return CARD_RESULT_NOFILE;
}

s32 CARDFormat(s32 chan) { return CARDCheck(chan); }
s32 CARDGetSerialNo(s32 chan, u64* serialNo) {
  if (!serialNo) return CARD_RESULT_FATAL_ERROR;
  if (CARDCheck(chan) != CARD_RESULT_READY) return CARDCheck(chan);
  *serialNo = 0x4753414530310001ull;
  return CARD_RESULT_READY;
}

s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStat* stat) {
  FhCardOpenFile* openFile = fhCardOpenFile(chan, fileNo);
  long current;
  long length;
  if (!stat || !openFile) return CARD_RESULT_NOFILE;
  current = ftell(openFile->stream);
  if (current < 0 || fseek(openFile->stream, 0, SEEK_END) != 0) return CARD_RESULT_IOERROR;
  length = ftell(openFile->stream);
  if (length < 0 || fseek(openFile->stream, current, SEEK_SET) != 0) return CARD_RESULT_IOERROR;
  memset(stat, 0, sizeof(*stat));
  memcpy(stat->fileName, openFile->name, strlen(openFile->name) + 1);
  stat->length = (u32)length;
  memcpy(stat->gameName, sCardGameName, sizeof(stat->gameName));
  memcpy(stat->company, sCardCompany, sizeof(stat->company));
  stat->iconAddr = UINT32_MAX;
  stat->commentAddr = UINT32_MAX;
  return CARD_RESULT_READY;
}

void CARDInit(const char* game, const char* maker) {
  if (game) memcpy(sCardGameName, game, sizeof(sCardGameName));
  if (maker) memcpy(sCardCompany, maker, sizeof(sCardCompany));
}

s32 CARDMount(s32 chan, void* workArea, CARDCallback detachCallback) {
  (void)workArea;
  (void)detachCallback;
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  sCardMountedMask |= 1u << chan;
  return CARD_RESULT_READY;
}

s32 CARDOpen(s32 chan, const char* fileName, CARDFileInfo* fileInfo) {
  char path[FH_CARD_PATH_BYTES];
  FILE* stream;
  long length;
  s32 result;
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  if (!(sCardMountedMask & (1u << chan))) return CARD_RESULT_NOCARD;
  if (!fileInfo) return CARD_RESULT_ENCODING;
  result = fhCardPath(chan, fileName, path);
  if (result != CARD_RESULT_READY) return result;
  stream = fopen(path, "rb+");
  if (!stream) return CARD_RESULT_NOFILE;
  if (fseek(stream, 0, SEEK_END) != 0 || (length = ftell(stream)) < 0 || length > INT32_MAX ||
      fseek(stream, 0, SEEK_SET) != 0) {
    fclose(stream);
    return CARD_RESULT_IOERROR;
  }
  result = fhCardTrackFile(chan, fileName, stream, (s32)length, fileInfo);
  if (result != CARD_RESULT_READY) fclose(stream);
  return result;
}

s32 CARDProbeEx(s32 chan, s32* memSize, s32* sectorSize) {
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  if (memSize) *memSize = FH_CARD_MAX_FILE_BYTES;
  if (sectorSize) *sectorSize = 0x2000;
  return CARD_RESULT_READY;
}

s32 CARDRead(const CARDFileInfo* fileInfo, void* addr, s32 length, s32 offset) {
  FhCardOpenFile* openFile;
  if (!fileInfo || (length && !addr) || length < 0 || offset < 0) return CARD_RESULT_IOERROR;
  openFile = fhCardOpenFile(fileInfo->chan, fileInfo->fileNo);
  if (!openFile) return CARD_RESULT_NOFILE;
  if (offset > fileInfo->length || length > fileInfo->length - offset) return CARD_RESULT_IOERROR;
  if (fseek(openFile->stream, offset, SEEK_SET) != 0 || fread(addr, 1, (size_t)length, openFile->stream) != (size_t)length) {
    return CARD_RESULT_IOERROR;
  }
  return CARD_RESULT_READY;
}

void CARDSetCardImagePath(const char* path, s32 chan) { (void)path; (void)chan; }
void CARDSetLoadType(CARDFileType type) { (void)type; }

s32 CARDSetStatus(s32 chan, s32 fileNo, const CARDStat* stat) {
  if (!stat) return CARD_RESULT_ENCODING;
  return fhCardOpenFile(chan, fileNo) ? CARD_RESULT_READY : CARD_RESULT_NOFILE;
}

s32 CARDUnmount(s32 chan) {
  if (chan < 0 || chan >= FH_CARD_CHANNELS) return CARD_RESULT_WRONGDEVICE;
  for (s32 index = 0; index < FH_CARD_OPEN_FILES; index++) {
    FhCardOpenFile* openFile = &sCardOpenFiles[index];
    if (openFile->stream && openFile->chan == chan) {
      fclose(openFile->stream);
      memset(openFile, 0, sizeof(*openFile));
    }
  }
  sCardMountedMask &= ~(1u << chan);
  return CARD_RESULT_READY;
}

s32 CARDWrite(const CARDFileInfo* fileInfo, const void* addr, s32 length, s32 offset) {
  FhCardOpenFile* openFile;
  if (!fileInfo || (length && !addr) || length < 0 || offset < 0) return CARD_RESULT_IOERROR;
  openFile = fhCardOpenFile(fileInfo->chan, fileInfo->fileNo);
  if (!openFile) return CARD_RESULT_NOFILE;
  if (offset > fileInfo->length || length > fileInfo->length - offset) return CARD_RESULT_IOERROR;
  if (fseek(openFile->stream, offset, SEEK_SET) != 0 || fwrite(addr, 1, (size_t)length, openFile->stream) != (size_t)length ||
      fflush(openFile->stream) != 0) {
    return CARD_RESULT_IOERROR;
  }
  return CARD_RESULT_READY;
}
uintptr_t fhAIGetDMAStartAddr(void) { return sAIDmaStartAddr; }
int fhAIPrepareStream(void* fileInfoPtr) {
  DVDFileInfo* fileInfo = (DVDFileInfo*)fileInfoPtr;
  u8* data;
  s32 bytesRead;
  if (fileInfo == NULL || fileInfo->length == 0 || (fileInfo->length & 31u) != 0) {
    return 0;
  }
  data = (u8*)malloc(fileInfo->length);
  if (data == NULL) {
    xsdk_log_write("audio: ADP stream allocation failed len=%u", (unsigned)fileInfo->length);
    return 0;
  }
  bytesRead = DVDReadPrio(fileInfo, data, (s32)fileInfo->length, 0, 2);
  if (bytesRead != (s32)fileInfo->length) {
    xsdk_log_write("audio: ADP stream read failed %d/%u bytes", (int)bytesRead, (unsigned)fileInfo->length);
    free(data);
    return 0;
  }
  free(sAIStreamData);
  sAIStreamData = data;
  sAIStreamLength = fileInfo->length;
  sAIStreamOffset = 0;
  sAIStreamSampleCount = 0;
  sAIStreamHistLeft1 = 0;
  sAIStreamHistLeft2 = 0;
  sAIStreamHistRight1 = 0;
  sAIStreamHistRight2 = 0;
  sAIStreamBlockPos = 28;
  sAIStreamPlayState = AI_STREAM_STOP;
  xsdk_log_write("audio: ADP stream prepared len=%u", (unsigned)fileInfo->length);
  return 1;
}
void fhControlsInit(void) {}
void fhControlsUpdate(void) {}
void fhMusyxConfigure(void) {
  const SND_PC_CONFIG config = {FH_XAUDIO_RATE, FH_XAUDIO_CHANNELS};
  if (!sMusyxLockInitialized) {
    RtlInitializeCriticalSection(&sMusyxLock);
    sMusyxLockInitialized = 1;
  }
  if (!sMusyxFrame) {
    sMusyxFrame = MmAllocatePhysicalMemoryEx(
        0, FH_XAUDIO_CHANNELS * FH_XAUDIO_FRAME_SAMPLES * sizeof(float), PAGE_READWRITE, 0, UINT32_MAX, 0);
  }
  if (!sMusyxFrame) {
    xsdk_log_write("audio: XAudio frame allocation failed");
    return;
  }
  if (!sndPCSetSynchronization(fhMusyxEnter, fhMusyxLeave)) {
    xsdk_log_write("audio: MusyX synchronization setup failed");
    return;
  }
  if (!sndPCConfigure(&config)) {
    xsdk_log_write("audio: MusyX XAudio format setup failed");
    return;
  }
  sMusyxReady = 1;
}
static void fhMusyxDmaCallback(void) {}

void fhMusyxStartOutput(void) {
  const XAUDIO_RENDER_DRIVER_CLIENT client = {fhMusyxRenderFrame, 0};
  if (!sMusyxReady || __atomic_load_n(&sMusyxDriver, __ATOMIC_ACQUIRE)) {
    return;
  }
  uint32_t driver = 0;
  const uint32_t result = XAudioRegisterRenderDriverClient(&client, &driver);
  if (result != ERROR_SUCCESS) {
    xsdk_log_write("audio: XAudio client registration failed 0x%08X", (unsigned)result);
    return;
  }
  __atomic_store_n(&sMusyxDriver, driver, __ATOMIC_RELEASE);
  if (sAIDmaCallback == NULL) {
    AIRegisterDMACallback(fhMusyxDmaCallback);
  }
  AIStartDMA();
  xsdk_log_write("audio: XAudio renderer active driver=%u", (unsigned)driver);
}
void fhMusyxStopOutput(void) {
  if (sAIDmaCallback == fhMusyxDmaCallback) {
    AIRegisterDMACallback(NULL);
  }
  AIStopDMA();
  uint32_t driver = __atomic_exchange_n(&sMusyxDriver, 0, __ATOMIC_ACQ_REL);
  if (driver && XAudioUnregisterRenderDriverClient(driver) != ERROR_SUCCESS) {
    xsdk_log_write("audio: XAudio client unregistration failed driver=%u", (unsigned)driver);
  }
}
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
  if (sArena == NULL) {
    void* raw = malloc(FH_ARENA_BYTES + 32u);
    if (raw != NULL) {
      sArena = (u8*)(((uintptr_t)raw + 31u) & ~(uintptr_t)31u);
      sArenaLo = sArena;
      sArenaHi = sArena + FH_ARENA_BYTES;
    }
  }
  xsdk_log_write("runtime: OSInit arena %u MiB heap=%s at %p", (unsigned)(FH_ARENA_BYTES / (1024u * 1024u)),
                 sArena != NULL ? "dyn" : "FAILED", sArenaLo);
}
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu) {}
OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler) { return 0; }
void OSSetProgressiveMode(u32 on) {}
void OSSetSaveRegion(void* start, void* end) {}
void OSSetSoundMode(u32 mode) {}
static const u32 sPadChannelBits[PAD_CHANMAX] = {
    PAD_CHAN0_BIT, PAD_CHAN1_BIT, PAD_CHAN2_BIT, PAD_CHAN3_BIT};
static u32 sPadConnectedMask;
static s16 sPadCenter[PAD_CHANMAX][4];
static PADKeyButtonBinding sPadKeyButtons[PAD_CHANMAX][PAD_BUTTON_COUNT];
static PADKeyAxisBinding sPadKeyAxes[PAD_CHANMAX][PAD_BUTTON_COUNT];
static int sPadKeyButtonsReady[PAD_CHANMAX];
static int sPadKeyAxesReady[PAD_CHANMAX];
static int sPadKeyboardActive[PAD_CHANMAX];

static s8 fhPadScaleAxis(s16 value, s16 center) {
  int32_t scaled = ((int32_t)value - center) / 256;
  if (scaled > 127) scaled = 127;
  if (scaled < -128) scaled = -128;
  return (s8)scaled;
}

static void fhPadClampStick(s8* px, s8* py, int max, int xy, int min) {
  int x = *px;
  int y = *py;
  int signX = x < 0 ? -1 : 1;
  int signY = y < 0 ? -1 : 1;
  int d;

  if (x < 0) x = -x;
  if (y < 0) y = -y;
  x = x <= min ? 0 : x - min;
  y = y <= min ? 0 : y - min;
  if (x == 0 && y == 0) {
    *px = 0;
    *py = 0;
    return;
  }
  x = x * max / (127 - min);
  y = y * max / (127 - min);
  if (y <= x) {
    d = xy * x + (max - xy) * y;
  } else {
    d = xy * y + (max - xy) * x;
  }
  if (xy * max < d) {
    x = xy * max * x / d;
    y = xy * max * y / d;
  }
  *px = (s8)(signX * x);
  *py = (s8)(signY * y);
}

static void fhPadClampTrigger(u8* trigger) {
  if (*trigger <= 30) {
    *trigger = 0;
  } else {
    if (*trigger > 180) *trigger = 180;
    *trigger = (u8)(*trigger - 30);
  }
}

void PADClamp(PADStatus* status) {
  if (!status) return;
  for (u32 port = 0; port < PAD_CHANMAX; port++) {
    if (status[port].err != PAD_ERR_NONE) continue;
    fhPadClampStick(&status[port].stickX, &status[port].stickY, 72, 40, 15);
    fhPadClampStick(&status[port].substickX, &status[port].substickY, 59, 31, 15);
    fhPadClampTrigger(&status[port].triggerLeft);
    fhPadClampTrigger(&status[port].triggerRight);
  }
}

void PADControlMotor(u32 chan, u32 cmd) {
  INPUT_VIBRATION vibration = {0, 0};
  if (chan >= PAD_CHANMAX) return;
  if (cmd == PAD_MOTOR_RUMBLE) {
    vibration.left_motor_speed = 65535;
    vibration.right_motor_speed = 65535;
  }
  (void)XamInputSetState(chan, 0, &vibration);
}

PADKeyButtonBinding* PADGetKeyButtonBindings(u32 port, u32* buttonCount) {
  if (port >= PAD_CHANMAX || !sPadKeyButtonsReady[port]) return 0;
  if (buttonCount) *buttonCount = PAD_BUTTON_COUNT;
  return sPadKeyButtons[port];
}

PADKeyAxisBinding* PADGetKeyAxisBindings(u32 port, u32* axisCount) {
  if (port >= PAD_CHANMAX || !sPadKeyAxesReady[port]) return 0;
  if (axisCount) *axisCount = PAD_AXIS_COUNT;
  return sPadKeyAxes[port];
}

BOOL PADInit(void) {
  INPUT_STATE state;
  sPadConnectedMask = 0;
  for (u32 port = 0; port < PAD_CHANMAX; port++) {
    if (XamInputGetState(port, 0, &state) == ERROR_SUCCESS) {
      sPadConnectedMask |= sPadChannelBits[port];
    }
  }
  xsdk_log_write("input: PADInit connected-mask=0x%08X", (unsigned)sPadConnectedMask);
  return TRUE;
}

u32 PADRead(PADStatus* status) {
  u32 connectedMask = 0;
  if (!status) return PAD_ERR_TRANSFER;
  memset(status, 0, sizeof(PADStatus) * PAD_CHANMAX);
  for (u32 port = 0; port < PAD_CHANMAX; port++) {
    INPUT_STATE state;
    PADStatus* current = &status[port];
    const uint32_t result = XamInputGetState(port, 0, &state);
    if (result != ERROR_SUCCESS) {
      current->err = PAD_ERR_NO_CONTROLLER;
      continue;
    }
    u16 button = 0;
    const u16 native = state.gamepad.buttons;
    if (native & INPUT_GAMEPAD_DPAD_UP) button |= PAD_BUTTON_UP;
    if (native & INPUT_GAMEPAD_DPAD_DOWN) button |= PAD_BUTTON_DOWN;
    if (native & INPUT_GAMEPAD_DPAD_LEFT) button |= PAD_BUTTON_LEFT;
    if (native & INPUT_GAMEPAD_DPAD_RIGHT) button |= PAD_BUTTON_RIGHT;
    if (native & INPUT_GAMEPAD_A) button |= PAD_BUTTON_A;
    if (native & INPUT_GAMEPAD_B) button |= PAD_BUTTON_B;
    if (native & INPUT_GAMEPAD_X) button |= PAD_BUTTON_X;
    if (native & INPUT_GAMEPAD_Y) button |= PAD_BUTTON_Y;
    if (native & INPUT_GAMEPAD_START) button |= PAD_BUTTON_START;
    if (native & INPUT_GAMEPAD_BACK) button |= PAD_BUTTON_BACK;
    if (native & INPUT_GAMEPAD_GUIDE) button |= PAD_BUTTON_GUIDE;
    if (native & INPUT_GAMEPAD_LEFT_THUMB) button |= PAD_BUTTON_LEFT_STICK;
    if (native & INPUT_GAMEPAD_RIGHT_THUMB) button |= PAD_BUTTON_RIGHT_STICK;
    if ((native & INPUT_GAMEPAD_LEFT_SHOULDER) || state.gamepad.left_trigger > 30) button |= PAD_TRIGGER_L;
    if ((native & INPUT_GAMEPAD_RIGHT_SHOULDER) || state.gamepad.right_trigger > 30) button |= PAD_TRIGGER_R;
    current->button = button;
    current->stickX = fhPadScaleAxis(state.gamepad.thumb_lx, sPadCenter[port][0]);
    current->stickY = fhPadScaleAxis(state.gamepad.thumb_ly, sPadCenter[port][1]);
    current->substickX = fhPadScaleAxis(state.gamepad.thumb_rx, sPadCenter[port][2]);
    current->substickY = fhPadScaleAxis(state.gamepad.thumb_ry, sPadCenter[port][3]);
    current->triggerLeft = state.gamepad.left_trigger;
    current->triggerRight = state.gamepad.right_trigger;
    current->err = PAD_ERR_NONE;
    connectedMask |= sPadChannelBits[port];
  }
  if (connectedMask != sPadConnectedMask) {
    xsdk_log_write("input: PAD hotplug connected-mask=0x%08X", (unsigned)connectedMask);
    sPadConnectedMask = connectedMask;
  }
  return connectedMask;
}

BOOL PADRecalibrate(u32 mask) {
  for (u32 port = 0; port < PAD_CHANMAX; port++) {
    if (!(mask & sPadChannelBits[port])) continue;
    INPUT_STATE state;
    if (XamInputGetState(port, 0, &state) != ERROR_SUCCESS) {
      memset(sPadCenter[port], 0, sizeof(sPadCenter[port]));
      continue;
    }
    const s16 axes[4] = {state.gamepad.thumb_lx, state.gamepad.thumb_ly,
                         state.gamepad.thumb_rx, state.gamepad.thumb_ry};
    for (u32 axis = 0; axis < 4; axis++) {
      int32_t value = axes[axis];
      sPadCenter[port][axis] = value > -4096 && value < 4096 ? axes[axis] : 0;
    }
  }
  return TRUE;
}

BOOL PADReset(u32 mask) {
  (void)mask;
  return TRUE;
}

BOOL PADSetKeyAxisBindings(u32 port, PADKeyAxisBinding bindings[PAD_BUTTON_COUNT]) {
  if (port >= PAD_CHANMAX || !bindings) return FALSE;
  memcpy(sPadKeyAxes[port], bindings, sizeof(PADKeyAxisBinding) * PAD_AXIS_COUNT);
  sPadKeyAxesReady[port] = 1;
  return TRUE;
}
void PADSetKeyboardActive(u32 port, BOOL active) {
  if (port < PAD_CHANMAX) sPadKeyboardActive[port] = active != FALSE;
}
BOOL PADSetKeyButtonBindings(u32 port, PADKeyButtonBinding bindings[PAD_BUTTON_COUNT]) {
  if (port >= PAD_CHANMAX || !bindings) return FALSE;
  memcpy(sPadKeyButtons[port], bindings, sizeof(PADKeyButtonBinding) * PAD_BUTTON_COUNT);
  sPadKeyButtonsReady[port] = 1;
  return TRUE;
}
u32 THPAudioDecode(s16* audioBuffer, const u8* audioFrame, s32 flag) { return 0; }
BOOL THPInit(void) { return 0; }
s32 THPVideoDecode(const void* file, void* tileY, void* tileU, void* tileV, void* work) { return 0; }
#ifndef FOXHOLLOW_AURORA_GX
void VIConfigure(const GXRenderModeObj *rm) { (void)rm; }
void VIFlush(void) { __asm__ volatile("sync" ::: "memory"); }
#endif
u32 VIGetDTVStatus(void) { return 1; }
u32 VIGetNextField(void) { return 0; }
#ifndef FOXHOLLOW_AURORA_GX
u32 VIGetTvFormat(void) { return 0; }
void VIInit(void) {
  XsdkPresentStats stats;
  xsdk_present_stats(&stats);
  sRetraceCount = stats.vblanks;
  sPreRetraceCallback = 0;
  sPostRetraceCallback = 0;
  xsdk_log_write("runtime: VIInit retrace=%u", sRetraceCount);
}
#endif
void VISetBlack(BOOL black) {}
void VISetNextFrameBuffer(void *fb) {}
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback cb) {
  VIRetraceCallback previous = sPostRetraceCallback;
  sPostRetraceCallback = cb;
  return previous;
}
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback cb) {
  VIRetraceCallback previous = sPreRetraceCallback;
  sPreRetraceCallback = cb;
  return previous;
}
