#include <dolphin/os.h>
#include "shim_log.h"

#ifdef __XSDK__
#include <xsdk/thread.h>
#endif

void OSInitMessageQueue(OSMessageQueue* mq, OSMessage* msgArray, s32 msgCount) {
    mq->msgArray = msgArray;
    mq->msgCount = msgCount;
    mq->firstIndex = 0;
    mq->usedCount = 0;
}

BOOL OSSendMessage(OSMessageQueue* mq, OSMessage msg, s32 flags) {
    s32 lastIndex;
    if (mq->usedCount >= mq->msgCount) {
#ifdef __XSDK__
        if (flags & OS_MESSAGE_BLOCK) {
            while (mq->usedCount >= mq->msgCount || OSGetCurrentThread()->suspend > 0) {
                if (OSGetCurrentThread()->state == OS_THREAD_STATE_MORIBUND) {
                    ExTerminateThread(0);
                }
                xsdk_thread_sleep(1);
            }
        } else
#endif
        {
            return 0;
        }
    }
    lastIndex = (mq->firstIndex + mq->usedCount) % mq->msgCount;
    mq->msgArray[lastIndex] = msg;
    mq->usedCount++;
    return 1;
}

BOOL OSReceiveMessage(OSMessageQueue* mq, OSMessage* msg, s32 flags) {
    if (mq->usedCount == 0) {
#ifdef __XSDK__
        if (flags & OS_MESSAGE_BLOCK) {
            while (mq->usedCount == 0 || OSGetCurrentThread()->suspend > 0) {
                if (OSGetCurrentThread()->state == OS_THREAD_STATE_MORIBUND) {
                    ExTerminateThread(0);
                }
                xsdk_thread_sleep(1);
            }
        } else
#endif
        {
            return 0;
        }
    }
    if (msg) {
        *msg = mq->msgArray[mq->firstIndex];
    }
    mq->firstIndex = (mq->firstIndex + 1) % mq->msgCount;
    mq->usedCount--;
    return 1;
}
