// Thief PPC: x:\prj\tech\libsrc\darkloop\loopdisp.cpp. The diagnostics
// (message tracking, timings, heap checks, VTune profiling) are debug
// aids of DromEd: their settings are kept, nothing is measured.

#include "loopdisp.h"
#include "appagg.h"

static const char kFile[] = "x:\\prj\\tech\\libsrc\\darkloop\\loopdisp.cpp";

// Dromed.exe 0x0061BBD0: the list index of a message, its lowest bit.
static uint MessageIndex(eLoopMessage message)
{
    uint bit = 1, index = 0;

    while ((message & bit) == 0 && bit != 0) {
        ++index;
        bit <<= 1;
    }
    return index;
}

// Dromed.exe 0x0061A710: the list including its terminator.
static sLoopModeInitParm *CopyInitParms(const sLoopModeInitParm *init)
{
    sLoopModeInitParm *copy;
    uint count = 0;

    if (init == NULL)
        return NULL;
    while (init[count].pID != NULL)
        ++count;
    copy = (sLoopModeInitParm *)malloc((count + 1) * sizeof(sLoopModeInitParm));
    memcpy(copy, init, (count + 1) * sizeof(sLoopModeInitParm));
    return copy;
}

// Dromed.exe 0x0061ACE0: a client's constraints, as absolute pairs, into
// the table of every message they name.
static void AddConstraints(ConstraintTable *constraints, const sLoopClientDesc *desc)
{
    const sLoopConstraint *constraint;
    sAbsoluteConstraint pair;
    uint bit, index;

    for (constraint = desc->dispatchConstraints; constraint->constraint.kind != kNullConstraint; ++constraint) {
        if (constraint->constraint.kind != kConstrainBefore && constraint->constraint.kind != kConstrainAfter)
            CriticalMsg("Bad constraint", kFile, 0x93);
        if (constraint->constraint.kind == kConstrainBefore) {
            pair.pFirst = desc->pID;
            pair.pSecond = constraint->constraint.pID;
        } else {
            pair.pFirst = constraint->constraint.pID;
            pair.pSecond = desc->pID;
        }
        for (bit = 1, index = 0; bit != 0; bit <<= 1, ++index) {
            if ((constraint->messages & bit) != 0)
                constraints[index].Append(pair);
        }
    }
}

// Dromed.exe 0x0061A580: the mode's clients, then the base mode's; sorted;
// then kMsgStart. The dispatcher always takes kMsgStart and kMsgEnd.
cLoopDispatch::cLoopDispatch(ILoopMode *mode, sLoopModeInitParmList init, tLoopMessageSet messages)
    : m_nRefs(1), m_Messages(messages | kMsgStart | kMsgEnd), m_pMode(mode), m_fDiagnostics(0),
      m_DiagnosticMessages(0), m_ProfileMessages(0), m_pProfileClient(NULL)
{
    ConstraintTable constraints[kNumLoopMessages];
    ILoopManager *manager;
    ILoopMode *baseMode;

    m_pInit = CopyInitParms(init);
    AddClientsFromMode(mode, constraints);
    manager = AppGetObj(ILoopManager);
    if (manager != NULL) {
        baseMode = manager->GetBaseMode();
        AddClientsFromMode(baseMode, constraints);
        if (baseMode != NULL)
            baseMode->Release();
    }
    SortClients(constraints);
    if (manager != NULL)
        manager->Release();
    SendSimpleMessage(kMsgStart);
}

// Dromed.exe 0x0061ADA0
cLoopDispatch::~cLoopDispatch()
{
    uint i;

    SendMessage(kMsgEnd, NULL, kDispatchReverse);
    for (i = 0; i < m_Clients.Size(); ++i) {
        if (m_Clients[i]->pClient != NULL)
            m_Clients[i]->pClient->Release();
        m_Clients[i]->pClient = NULL;
    }
    free(m_pInit);
    for (i = 0; i < m_Clients.Size(); ++i)
        delete m_Clients[i];
}

// Dromed.exe 0x0061A520
HRESULT cLoopDispatch::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILoopDispatch) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cLoopDispatch::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x0061A780
void cLoopDispatch::SortClients(ConstraintTable *constraints)
{
    uint i;

    for (i = 0; i < kNumLoopMessages; ++i)
        cPriGuidSetBase::Sort(m_ClientsByMessage[i], constraints[i].AsPointer(), constraints[i].Size());
}

// Dromed.exe 0x0061A810: each client ID of the mode once. An ID the
// manager has no client for may name a mode, whose clients are added in
// its place.
void cLoopDispatch::AddClientsFromMode(ILoopMode *mode, ConstraintTable *constraints)
{
    ILoopManager *manager;
    const sLoopModeDesc *modeDesc;
    const sLoopClientDesc *desc;
    tLoopClientID *id;
    tLoopClientData data;
    const sLoopModeInitParm *init;
    ILoopClient *client;
    ILoopMode *subMode;
    sClientInfo *info;
    uint i, j, bit, index;
    int found;

    if (mode == NULL)
        return;
    manager = AppGetObj(ILoopManager);
    if (manager == NULL)
        CriticalMsg("Failed to locate ILoopManager implementation", kFile, 0xB3);
    modeDesc = mode->Describe();
    for (i = 0; i < modeDesc->nClients; ++i) {
        id = modeDesc->ppClientIDs[i];
        if (IsEqualGUID(id, &GUID_NULL))
            continue;
        found = FALSE;
        for (j = 0; j < m_Clients.Size(); ++j) {
            if (IsEqualGUID(id, m_Clients[j]->pID))
                found = TRUE;
        }
        if (found)
            continue;

        data = NULL;
        if (m_pInit != NULL) {
            for (init = m_pInit; init->pID != NULL; ++init) {
                if (IsEqualGUID(init->pID, id)) {
                    data = init->data;
                    break;
                }
            }
        }
        client = NULL;
        manager->GetClient(id, data, &client);
        if (client == NULL) {
            subMode = manager->GetMode(id);
            if (subMode != NULL) {
                AddClientsFromMode(subMode, constraints);
                subMode->Release();
            }
            continue;
        }

        desc = client->GetDescription();
        info = new sClientInfo;
        info->pID = id;
        info->priority = desc->priority;
        info->pClient = client;
        info->interests = desc->interests;
        strncpy(info->szName, desc->szName, sizeof(info->szName) - 1);
        info->szName[sizeof(info->szName) - 1] = 0;
        m_Clients.Append(info);
        for (bit = 1, index = 0; bit != 0; bit <<= 1, ++index) {
            if ((info->interests & bit & m_Messages) != 0)
                m_ClientsByMessage[index].Append(info);
        }
        AddConstraints(constraints, desc);
    }
    if (manager != NULL)
        manager->Release();
}

// Dromed.exe 0x0061B700: forward or reverse through the message's list
// (the count taken once); a client that answers kLoopDispatchHalt stops
// it with E_FAIL. S_FALSE when the dispatcher does not take the message.
HRESULT cLoopDispatch::SendMessage(eLoopMessage message, tLoopMessageData data, int flags)
{
    int last, i;

    if ((m_Messages & message) == 0)
        return S_FALSE;
    cDynArray<sPriGuidSetEntry *> &clients = m_ClientsByMessage[MessageIndex(message)];
    last = (int)clients.Size() - 1;
    for (i = 0; i <= last; ++i) {
        sClientInfo *info = (sClientInfo *)clients[(flags & kDispatchForward) ? i : last - i];

        if (info->pClient->ReceiveMessage(message, data) == kLoopDispatchHalt)
            return E_FAIL;
    }
    return S_OK;
}

// Dromed.exe 0x0061BCC0
HRESULT cLoopDispatch::SendSimpleMessage(eLoopMessage message)
{
    return SendMessage(message, NULL, kDispatchForward);
}

// Dromed.exe 0x0061BCE0
HRESULT cLoopDispatch::PostMessage(eLoopMessage message, tLoopMessageData data, int flags)
{
    sLoopQueueMessage queued;

    queued.message = message;
    queued.data = data;
    queued.flags = flags;
    queued.unused = 0;
    m_Queue.Append(queued);
    return S_OK;
}

// Dromed.exe 0x0061BD50: no flags, so the message goes in reverse order
// when it is processed.
HRESULT cLoopDispatch::PostSimpleMessage(eLoopMessage message)
{
    return PostMessage(message, NULL, 0);
}

// Dromed.exe 0x0061BDC0: S_FALSE for an empty queue; stops at the first
// message whose send does not return S_OK (S_FALSE included) and returns
// that result, the rest staying queued.
HRESULT cLoopDispatch::ProcessQueue()
{
    HRESULT result = S_FALSE;

    while (!m_Queue.IsEmpty()) {
        sLoopQueueMessage queued = m_Queue.TakeHead();

        result = SendMessage(queued.message, queued.data, queued.flags);
        if (result != S_OK)
            break;
    }
    return result;
}

// Dromed.exe 0x0061BE10
const sLoopModeName *cLoopDispatch::Describe(sLoopModeInitParmList *pInit)
{
    if (pInit != NULL)
        *pInit = m_pInit;
    return m_pMode->GetName();
}

// Dromed.exe 0x0061BE40
void cLoopDispatch::SetDiagnostics(uint flags, tLoopMessageSet messages)
{
    m_fDiagnostics = flags;
    m_DiagnosticMessages = messages;
}

// Dromed.exe 0x0061BE60
void cLoopDispatch::GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages)
{
    *pFlags = m_fDiagnostics;
    *pMessages = m_DiagnosticMessages;
}

// Dromed.exe 0x0061BE80
void cLoopDispatch::SetProfile(tLoopMessageSet messages, tLoopClientID *id)
{
    m_ProfileMessages = messages;
    m_pProfileClient = id;
}

// Dromed.exe 0x0061BEA0
void cLoopDispatch::GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID)
{
    *pMessages = m_ProfileMessages;
    *pID = m_pProfileClient;
}
