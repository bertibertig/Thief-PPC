// Thief PPC: x:\prj\tech\libsrc\darkloop\loopque.cpp.

#include "loopque.h"

// Dromed.exe 0x0061BEC0
void cLoopQueue::PackAppend(const sLoopQueueMessage &message)
{
    if (m_iHead == 0) {
        CriticalMsg(LogFmt("Loop queue overflow (size is %d)", kLoopQueueSize),
                    "x:\\prj\\tech\\libsrc\\darkloop\\loopque.cpp", 0x18);
        return;
    }
    memmove(m_Messages, m_Messages + m_iHead, (m_iTail - m_iHead) * sizeof(sLoopQueueMessage));
    m_iTail -= m_iHead;
    m_iHead = 0;
    m_Messages[m_iTail++] = message;
}
