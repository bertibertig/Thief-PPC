// Thief PPC: x:\prj\tech\libsrc\darkloop\loopque.h: a dispatcher's queue
// of posted messages, 16 entries. Messages are appended at the tail and
// taken from the head; a full array is packed to the front, and only when
// nothing has been taken does it overflow.
#ifndef LOOPQUE_H
#define LOOPQUE_H

#include "looptype.h"

struct sLoopQueueMessage {
    eLoopMessage message;
    tLoopMessageData data;
    int flags;
    int unused;
};

#define kLoopQueueSize 16

class cLoopQueue {
public:
    cLoopQueue() : m_iHead(0), m_iTail(0) {}

    // Inline in cLoopDispatch::PostMessage.
    void Append(const sLoopQueueMessage &message)
    {
        if (m_iTail < kLoopQueueSize)
            m_Messages[m_iTail++] = message;
        else
            PackAppend(message);
    }

    int IsEmpty() const { return m_iHead == m_iTail; }
    const sLoopQueueMessage &TakeHead() { return m_Messages[m_iHead++]; }

private:
    void PackAppend(const sLoopQueueMessage &message);

    uint m_iHead;
    uint m_iTail;
    sLoopQueueMessage m_Messages[kLoopQueueSize];
};

#endif
