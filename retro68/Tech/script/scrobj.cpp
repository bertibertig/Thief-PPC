// Thief PPC: x:\prj\tech\libsrc\script\scrobj.cpp (Dromed.exe module
// scrobj.obj): an object's scripts, the table of those objects, and the
// scripts' data (scrobj.h).

#include "scrobj.h"

#include "scrptman.h"

cScrScriptInfo::cScrScriptInfo(const char *pszClassName) : pNext(NULL), pPrev(NULL), flags(0), pScript(NULL)
{
    className = (char *)malloc(strlen(pszClassName) + 1);
    strcpy(className, pszClassName);
}

// The infos only; Disconnect has released the scripts.
cScrObj::~cScrObj()
{
    while (m_pFirst != NULL) {
        cScrScriptInfo *info = m_pFirst;

        Remove(info);
        delete info;
    }
}

// By class name, with case.
cScrScriptInfo *cScrObj::Search(const char *pszClassName) const
{
    cScrScriptInfo *info;

    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if (strcmp(info->className, pszClassName) == 0)
            break;
    }
    return info;
}

void cScrObj::Prepend(cScrScriptInfo *info)
{
    info->pPrev = NULL;
    info->pNext = m_pFirst;
    if (m_pFirst == NULL)
        m_pLast = info;
    else
        m_pFirst->pPrev = info;
    m_pFirst = info;
}

void cScrObj::Remove(cScrScriptInfo *info)
{
    if (info->pPrev == NULL)
        m_pFirst = info->pNext;
    else
        info->pPrev->pNext = info->pNext;
    if (info->pNext == NULL)
        m_pLast = info->pPrev;
    else
        info->pNext->pPrev = info->pPrev;
    info->pNext = info->pPrev = NULL;
}

// Dromed.exe 0x00630E10: each class's factory makes the script; S_FALSE
// when a class is not loaded (or its factory failed).
HRESULT cScrObj::Connect()
{
    cScrScriptInfo *info;
    HRESULT result = S_OK;

    for (info = m_pFirst; info != NULL; info = info->pNext) {
        const sScrClassDesc *desc = g_pScriptMan->GetClass(info->className);

        if (desc != NULL)
            info->pScript = desc->pfnFactory(info->className, m_ObjId);
        if (info->pScript == NULL)
            result = S_FALSE;
    }
    return result;
}

// Dromed.exe 0x00630E60
HRESULT cScrObj::Disconnect()
{
    cScrScriptInfo *info;

    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if (info->pScript != NULL)
            info->pScript->Release();
        info->pScript = NULL;
    }
    return S_OK;
}

// Dromed.exe 0x00630E90: "BeginScript" (to the object, the current time)
// to each script that has not had it, in list order.
void cScrObj::DispatchBeginScripts()
{
    sScrMsg *msg = new sScrMsg(m_ObjId, "BeginScript");
    cScrScriptInfo *info;

    msg->time = g_pScriptMan->GetTime();
    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if (info->pScript != NULL && (info->flags & kSIF_SentBegin) == 0) {
            g_pScriptMan->DoSendDirect(info->pScript, msg, NULL);
            info->flags |= kSIF_SentBegin;
        }
    }
    msg->Release();
}

// Dromed.exe 0x00630FF0: "EndScript" to each script that had its
// BeginScript.
void cScrObj::DispatchEndScripts()
{
    sScrMsg *msg = new sScrMsg(m_ObjId, "EndScript");
    cScrScriptInfo *info;

    msg->time = g_pScriptMan->GetTime();
    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if (info->pScript != NULL && (info->flags & kSIF_SentBegin) != 0) {
            g_pScriptMan->DoSendDirect(info->pScript, msg, NULL);
            info->flags &= ~kSIF_SentBegin;
        }
    }
    msg->Release();
}

// Dromed.exe 0x00631150: the scripts without their BeginScript (with or
// without an IScript).
int cScrObj::CountUninitialized()
{
    cScrScriptInfo *info;
    int count = 0;

    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if ((info->flags & kSIF_SentBegin) == 0)
            ++count;
    }
    return count;
}

// Dromed.exe 0x00631170
void cScrObj::SetInfoFlags(int iFlags)
{
    cScrScriptInfo *info;

    for (info = m_pFirst; info != NULL; info = info->pNext)
        info->flags |= iFlags;
}

// Dromed.exe 0x00631190: for each script without its BeginScript the
// class name in 32 bytes (1.37: the name's buffer grown to 32 bytes; the
// port pads with zeros) and the object.
void cScrObj::SaveScrInfo(tPersistIOFunc pfnIO, void *pContextIO)
{
    cScrScriptInfo *info;

    for (info = m_pFirst; info != NULL; info = info->pNext) {
        if ((info->flags & kSIF_SentBegin) == 0) {
            char name[kScrMaxClassName + 1];
            ObjID obj = m_ObjId;

            memset(name, 0, sizeof(name));
            strncpy(name, info->className, kScrMaxClassName);
            pfnIO(pContextIO, name, sizeof(name));
            sPersistent::IOLE32(pfnIO, pContextIO, FALSE, &obj);
        }
    }
}

// Dromed.exe 0x00631250: the first tag naming a script of the object.
int cScrObjFilter::Find(cScrObj *obj)
{
    uint i;

    for (i = 0; i < m_Data.Size(); ++i) {
        if (obj->Search(m_Data[i].m_Class) != NULL && m_Data[i].m_obj == obj->GetObjID())
            return (int)i;
    }
    return -1;
}

// Dromed.exe 0x00631370
void cScrObjsTable::DisconnectAll()
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->Disconnect();
}

// Dromed.exe 0x006313B0
void cScrObjsTable::ConnectAll()
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->Connect();
}

// Dromed.exe 0x006313F0
void cScrObjsTable::DispatchBeginScriptsAll()
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->DispatchBeginScripts();
}

// Dromed.exe 0x00631430
void cScrObjsTable::DispatchEndScriptsAll()
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->DispatchEndScripts();
}

// Dromed.exe 0x00631470: objects the filter names get their BeginScripts,
// the others are marked as having had them.
void cScrObjsTable::DispatchBeginScriptsFiltered(cScrObjFilter *filter)
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle)) {
        if (filter->Find(obj) == -1)
            obj->SetInfoFlags(kSIF_SentBegin);
        else
            obj->DispatchBeginScripts();
    }
}

// Dromed.exe 0x006314E0
int cScrObjsTable::CountUninitializedAll()
{
    tHashSetHandle handle;
    cScrObj *obj;
    int count = 0;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        count += obj->CountUninitialized();
    return count;
}

// Dromed.exe 0x00631530
void cScrObjsTable::SetInfoFlagsAll(int iFlags)
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->SetInfoFlags(iFlags);
}

// Dromed.exe 0x00631580
void cScrObjsTable::SaveScrInfo(tPersistIOFunc pfnIO, void *pContextIO)
{
    tHashSetHandle handle;
    cScrObj *obj;

    for (obj = GetFirst(handle); obj != NULL; obj = GetNext(handle))
        obj->SaveScrInfo(pfnIO, pContextIO);
}

// Dromed.exe 0x00630260 (cHashSet<cScrObj *, int, cHashFunctions>::
// DestroyAll): every object with its infos, then the set is empty.
void cScrObjsTable::DestroyAll()
{
    tHashSetHandle handle;
    cScrObj *obj, *next;

    for (obj = GetFirst(handle); obj != NULL; obj = next) {
        next = GetNext(handle);
        delete obj;
    }
    SetEmpty();
}

// Dromed.exe 0x00630D40 (the factory) and SetScriptData's inline copy of
// the tag.
sScrDatum::sScrDatum(const sScrDatumTag *tag)
{
    objId = tag->objId;
    pszClass = (const char *)strcpy((char *)malloc(strlen(tag->pszClass) + 1), tag->pszClass);
    pszName = (const char *)strcpy((char *)malloc(strlen(tag->pszName) + 1), tag->pszName);
}

// Dromed.exe 0x0062F2D0
sScrDatum::~sScrDatum()
{
    free((void *)pszClass);
    free((void *)pszName);
}

static sPersistent *g_PersistFactorysScrDatum()
{
    return new sScrDatum;
}

static sPersistReg g_PersistRegsScrDatum(g_PersistFactorysScrDatum, "sScrDatum");

// Dromed.exe 0x00630DB0
const char *sScrDatum::GetName()
{
    return "sScrDatum";
}

// Dromed.exe 0x00630DC0: object, class, name, value.
BOOL sScrDatum::Persistence()
{
    Persistent(objId);
    Persistent(pszClass);
    Persistent(pszName);
    Persistent(value);
    return TRUE;
}

void cScriptsData::DestroyAll()
{
    tHashSetHandle handle;
    sScrDatum *datum, *next;

    for (datum = GetFirst(handle); datum != NULL; datum = next) {
        next = GetNext(handle);
        RemoveDatum(datum);
        delete datum;
    }
}
