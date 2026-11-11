// Thief PPC: x:\prj\tech\libsrc\darkloop\gloopcli.cpp: a loop client
// that hands its messages to a function (0x14 bytes in the original).

#include "loopapi.h"

class cGenericLoopClient : public ILoopClient {
public:
    // Dromed.exe 0x006186C0
    cGenericLoopClient(tLoopClientReceiveMessageFunc func, void *context, const sLoopClientDesc *desc)
        : m_nRefs(1), m_pfnReceiveMessage(func), m_pDesc(desc), m_pContext(context)
    {
    }
    virtual ~cGenericLoopClient() {}

    // Dromed.exe 0x00618660
    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_ILoopClient) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    virtual short GetVersion() { return 1; }
    virtual const sLoopClientDesc *GetDescription() { return m_pDesc; }
    // Dromed.exe 0x006186F0
    virtual eLoopMessageResult ReceiveMessage(eLoopMessage message, tLoopMessageData data)
    {
        return m_pfnReceiveMessage(m_pContext, message, data);
    }

private:
    ulong m_nRefs;
    tLoopClientReceiveMessageFunc m_pfnReceiveMessage;
    const sLoopClientDesc *m_pDesc;
    void *m_pContext;
};

// Dromed.exe 0x00618630
ILoopClient *CreateSimpleLoopClient(tLoopClientReceiveMessageFunc func, void *context,
                                    const sLoopClientDesc *desc)
{
    return new cGenericLoopClient(func, context, desc);
}
