#include <dolphin/os.h>
#include <dolphin/vi.h>
#include "shim_log.h"

#ifdef __XSDK__
#include <string.h>
#include <xsdk/kernel.h>
#include <xsdk/thread.h>

typedef struct {
  OSThread* thread;
  void* (*func)(void*);
  void* param;
  HANDLE handle;
  int used;
} FhThreadSlot;

static FhThreadSlot sThreadSlots[8];
#endif

static OSThread sMainThread = { .state = OS_THREAD_STATE_RUNNING };
static OSThread* sCurrentThread = &sMainThread;
static int sPumping;

#ifdef __XSDK__
static uint32_t fhThreadEntry(void* context) {
  FhThreadSlot* slot = (FhThreadSlot*)context;
  sCurrentThread = slot->thread;
  slot->thread->state = OS_THREAD_STATE_RUNNING;
  slot->thread->val = slot->func(slot->param);
  slot->thread->state = OS_THREAD_STATE_MORIBUND;
  slot->used = 0;
  return 0;
}
#endif

BOOL OSCreateThread(OSThread* thread, void* (*func)(void*), void* param, void* stack, u32 stackSize, s32 priority, u16 attributes) {
#ifdef __XSDK__
  FhThreadSlot* slot = NULL;
  if (thread == NULL || func == NULL) {
    return 0;
  }
  for (int i = 0; i < 8; i++) {
    if (!sThreadSlots[i].used) {
      slot = &sThreadSlots[i];
      break;
    }
  }
  if (slot == NULL) {
    return 0;
  }
  memset(thread, 0, sizeof(*thread));
  thread->state = OS_THREAD_STATE_READY;
  thread->attr = attributes;
  thread->priority = priority;
  thread->base = priority;
  thread->stackBase = (u8*)stack;
  thread->stackEnd = stack != NULL ? (u8*)stack + stackSize : NULL;
  slot->thread = thread;
  slot->func = func;
  slot->param = param;
  slot->used = 1;
  if (!NT_SUCCESS(xsdk_thread_create_on(&slot->handle, stackSize, fhThreadEntry, slot, 1))) {
    slot->used = 0;
    return 0;
  }
  return 1;
#else
  (void)func; (void)param; (void)stack; (void)stackSize; (void)priority; (void)attributes;
  FH_STUB_ONCE("OSCreateThread (thread not started; single-threaded port)");
  if (thread) {
    sCurrentThread = thread;
  }
  return 1;
#endif
}

#ifdef __XSDK__
void OSExitThread(void* val) {
  if (sCurrentThread != NULL) {
    sCurrentThread->val = val;
    sCurrentThread->state = OS_THREAD_STATE_MORIBUND;
  }
  ExTerminateThread(0);
}
#endif

s32 OSResumeThread(OSThread* thread) {
  s32 previous;
  if (thread == NULL) {
    return -1;
  }
  previous = thread->suspend;
  if (thread->suspend > 0) {
    thread->suspend--;
  }
  return previous;
}

s32 OSSuspendThread(OSThread* thread) {
  s32 previous;
  if (thread == NULL) {
    return -1;
  }
  previous = thread->suspend;
  thread->suspend++;
#ifdef __XSDK__
  if (thread == OSGetCurrentThread()) {
    while (thread->suspend > 0) {
      if (thread->state == OS_THREAD_STATE_MORIBUND) {
        ExTerminateThread(0);
      }
      xsdk_thread_sleep(1);
    }
  }
#endif
  return previous;
}

void OSCancelThread(OSThread* thread) {
  OSThreadQueue* queue;
  if (thread == NULL) {
    return;
  }
  thread->state = OS_THREAD_STATE_MORIBUND;
  queue = thread->queue;
  if (queue != NULL) {
    if (thread->link.prev != NULL) {
      thread->link.prev->link.next = thread->link.next;
    } else {
      queue->head = thread->link.next;
    }
    if (thread->link.next != NULL) {
      thread->link.next->link.prev = thread->link.prev;
    } else {
      queue->tail = thread->link.prev;
    }
    thread->link.next = NULL;
    thread->link.prev = NULL;
    thread->queue = NULL;
  }
#ifdef __XSDK__
  if (thread == OSGetCurrentThread()) {
    ExTerminateThread(0);
  }
#endif
}

void OSYieldThread(void) {
#ifdef __XSDK__
  (void)NtYieldExecution();
#else
  if (!sPumping) {
    sPumping = 1;
    VIWaitForRetrace();
    sPumping = 0;
  }
#endif
}
BOOL OSIsThreadSuspended(OSThread* thread) { return thread != NULL && thread->suspend > 0; }
BOOL OSIsThreadTerminated(OSThread* thread) {
  return thread != NULL && thread->state == OS_THREAD_STATE_MORIBUND;
}
BOOL OSSetThreadPriority(OSThread* thread, OSPriority priority) {
  if (thread == NULL) {
    return 0;
  }
  thread->priority = priority;
  thread->base = priority;
  return 1;
}
s32 OSGetThreadPriority(OSThread* thread) { return thread != NULL ? thread->priority : -1; }
BOOL OSJoinThread(OSThread* thread, void** val) {
  if (thread == NULL || thread->state == OS_THREAD_STATE_MORIBUND) {
    if (thread != NULL && val != NULL) {
      *val = thread->val;
    }
    return thread != NULL;
  }
#ifdef __XSDK__
  for (int i = 0; i < 8; i++) {
    if (sThreadSlots[i].thread == thread && sThreadSlots[i].used) {
      (void)NtWaitForSingleObjectEx(sThreadSlots[i].handle, 0, 0, NULL);
      break;
    }
  }
#endif
  if (val != NULL) {
    *val = thread->val;
  }
  return 1;
}
void OSDetachThread(OSThread* thread) {
  if (thread == NULL) {
    return;
  }
  thread->attr |= OS_THREAD_ATTR_DETACH;
#ifdef __XSDK__
  for (int i = 0; i < 8; i++) {
    if (sThreadSlots[i].thread == thread && sThreadSlots[i].used) {
      (void)NtClose(sThreadSlots[i].handle);
      sThreadSlots[i].handle = 0;
      break;
    }
  }
#endif
}
void OSSleepThread(OSThreadQueue* queue) {
  OSThread* thread;
  if (sPumping) {
    return;
  }
  if (queue == NULL) {
    sPumping = 1;
    VIWaitForRetrace();
    sPumping = 0;
    return;
  }
  thread = OSGetCurrentThread();
  if (thread->queue != NULL) {
    return;
  }
  thread->link.next = NULL;
  thread->link.prev = queue->tail;
  if (queue->tail != NULL) {
    queue->tail->link.next = thread;
  } else {
    queue->head = thread;
  }
  queue->tail = thread;
  thread->queue = queue;
  thread->state = OS_THREAD_STATE_WAITING;
  while (thread->queue != NULL) {
    sPumping = 1;
    VIWaitForRetrace();
    sPumping = 0;
#ifdef __XSDK__
    if (thread->state == OS_THREAD_STATE_MORIBUND) {
      ExTerminateThread(0);
    }
#endif
  }
#ifdef __XSDK__
  while (thread->suspend > 0) {
    xsdk_thread_sleep(1);
  }
#endif
}
void OSInitThreadQueue(OSThreadQueue* queue) {
  if (queue != NULL) {
    queue->head = NULL;
    queue->tail = NULL;
  }
}
void OSWakeupThread(OSThreadQueue* queue) {
  OSThread* thread;
  if (queue == NULL || queue->head == NULL) {
    return;
  }
  thread = queue->head;
  queue->head = thread->link.next;
  if (queue->head != NULL) {
    queue->head->link.prev = NULL;
  } else {
    queue->tail = NULL;
  }
  thread->link.next = NULL;
  thread->link.prev = NULL;
  thread->queue = NULL;
  thread->state = OS_THREAD_STATE_RUNNING;
}
OSThread* OSGetCurrentThread(void) { return sCurrentThread; }
