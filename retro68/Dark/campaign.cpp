// Thief PPC: src\engfeat\campaign.cpp (Dromed.exe module campaign.obj),
// the campaign (campaign.h): cCampaign on cBaseCampaign, a
// cDispatch<cBaseCampaign> whose listeners hear the campaign's messages.
// New resets and builds the default campaign; Save saves it; Load resets
// it, loads it and cleans up after the load.

#include "campaign.h"

#include "aggmemb.h"
#include "appagg.h"
#include "dbasemsg.h"

DEFINE_LG_GUID(IID_ICampaign, 0x1E5);

// A listener in the dispatcher's list (cSimpleListSet's node: next, prev,
// the copied desc).
struct sCampaignListener {
    sCampaignListener *pNext;
    sCampaignListener *pPrev;
    sDispatchListenerDesc desc;
};

class cCampaign : public ICampaign {
public:
    cCampaign(IUnknown *outer);
    virtual ~cCampaign();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT Listen(const sDispatchListenerDesc *desc);
    virtual HRESULT Unlisten(const GUID *id);
    virtual HRESULT SendMsg(const sDispatchMsg *msg);
    virtual HRESULT New();
    virtual HRESULT Save(ITagFile *file);
    virtual HRESULT Load(ITagFile *file);

private:
    HRESULT Send(ulong kind, ulong dbKind, ITagFile *file);
    static HRESULT ControlRelease(void *campaign)
    {
        delete (cCampaign *)campaign;
        return S_OK;
    }

    IUnknown *m_pOuter;            // +0x04
    sCampaignListener *m_pFirst;   // +0x10
    sCampaignListener *m_pLast;    // +0x14
    int m_nListeners;              // +0x18
};

cCampaign::cCampaign(IUnknown *outer) : m_pOuter(outer), m_pFirst(NULL), m_pLast(NULL), m_nListeners(0)
{
    sAggAddInfo info;

    if (outer != NULL) {
        info.pID = &IID_ICampaign;
        info.pszName = "IID_ICampaign";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, NULL, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x00407CD0
cCampaign::~cCampaign()
{
    sCampaignListener *listener, *next;

    for (listener = m_pFirst; listener != NULL; listener = next) {
        next = listener->pNext;
        delete listener;
    }
}

// cDispatch::Listen (idispat_.h, inlined): a listener with a new ID goes
// to the front; one with an ID already listening fails.
HRESULT cCampaign::Listen(const sDispatchListenerDesc *desc)
{
    sCampaignListener *listener;

    for (listener = m_pFirst; listener != NULL; listener = listener->pNext) {
        if (IsEqualGUID(listener->desc.pID, desc->pID))
            return E_FAIL;
    }
    listener = new sCampaignListener;
    listener->desc = *desc;
    listener->pPrev = NULL;
    listener->pNext = m_pFirst;
    if (m_pFirst == NULL)
        m_pLast = listener;
    else
        m_pFirst->pPrev = listener;
    m_pFirst = listener;
    ++m_nListeners;
    return S_OK;
}

// cDispatch::Unlisten: S_FALSE when the ID does not listen.
HRESULT cCampaign::Unlisten(const GUID *id)
{
    sCampaignListener *listener;

    for (listener = m_pFirst; listener != NULL; listener = listener->pNext) {
        if (!IsEqualGUID(listener->desc.pID, id))
            continue;
        if (listener->pPrev == NULL)
            m_pFirst = listener->pNext;
        else
            listener->pPrev->pNext = listener->pNext;
        if (listener->pNext == NULL)
            m_pLast = listener->pPrev;
        else
            listener->pNext->pPrev = listener->pPrev;
        delete listener;
        --m_nListeners;
        return S_OK;
    }
    return S_FALSE;
}

// Dromed.exe 0x00407EA0: to every listener interested in the kind.
HRESULT cCampaign::SendMsg(const sDispatchMsg *msg)
{
    sCampaignListener *listener, *next;

    for (listener = m_pFirst; listener != NULL; listener = next) {
        next = listener->pNext;
        if (msg->kind & listener->desc.interests)
            listener->desc.func(msg, &listener->desc);
    }
    return S_OK;
}

HRESULT cCampaign::Send(ulong kind, ulong dbKind, ITagFile *file)
{
    sCampaignMsg msg;

    msg.kind = kind;
    msg.db_kind = dbKind;
    msg.file = file;
    return SendMsg((const sDispatchMsg *)&msg);
}

// Dromed.exe 0x00407BC0
HRESULT cCampaign::New()
{
    HRESULT result = Send(kCampaignReset, kDatabaseReset, NULL);

    if (SUCCEEDED(result))
        result = Send(kCampaignDefault, kDatabaseDefault, NULL);
    return result;
}

// Dromed.exe 0x00407C20
HRESULT cCampaign::Save(ITagFile *file)
{
    return Send(kCampaignSave, kDatabaseSave, file);
}

// Dromed.exe 0x00407C50
HRESULT cCampaign::Load(ITagFile *file)
{
    HRESULT result = Send(kCampaignReset, kDatabaseReset, NULL);

    if (SUCCEEDED(result))
        result = Send(kCampaignLoad, kDatabaseLoad, file);
    if (SUCCEEDED(result))
        result = Send(kCampaignPostLoad, kDatabasePostLoad, file);
    return result;
}

// Dromed.exe 0x00407B10
void CampaignCreate(void)
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    new cCampaign(outer);
    SafeRelease(outer);
}
