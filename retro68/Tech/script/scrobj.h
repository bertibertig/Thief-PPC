// Thief PPC: x:\prj\tech\libsrc\script\scrobj.h (and scrobj.cpp): the
// objects that have scripts and the scripts' data.
//
// cScrObj (0x0C bytes in 1.37: first +0, last +4, object +8) is the list
// of an object's scripts in the order SetObjScripts was given them. A
// cScrScriptInfo (0x1C) is { next, prev, class name (cStr +8), flags
// +0x14, IScript * +0x18 }; flag kSIF_SentBegin says its BeginScript went
// out. Connect makes the scripts from the classes (a class that is not
// loaded leaves NULL), Disconnect releases them.
//
// cScrObjsTable is the hash set of those objects by object ID (HashPtr
// of the ID); cScriptsData the scripts' data by { object, class, name }
// (hash HashString(name) ^ HashPtr(object), names compared with case).
// sScrDatum (0x18) is { vtable, object +4, class +8, name +0x0C, value
// +0x10 }, persistent as object, class, name, value (no version).
#ifndef SCROBJ_H
#define SCROBJ_H

#include "dynarray.h"
#include "hashfns.h"
#include "hashset.h"
#include "scrptapi.h"

enum eScrScriptInfoFlags {
    kSIF_SentBegin = 0x01
};

class cScrScriptInfo {
public:
    cScrScriptInfo(const char *pszClassName);
    ~cScrScriptInfo() { free(className); }

    cScrScriptInfo *pNext;
    cScrScriptInfo *pPrev;
    char *className;
    uint flags;
    IScript *pScript;
};

class cScrObj {
public:
    cScrObj(ObjID objId) : m_pFirst(NULL), m_pLast(NULL), m_ObjId(objId) {}
    ~cScrObj();

    ObjID GetObjID() const { return m_ObjId; }
    cScrScriptInfo *GetFirst() const { return m_pFirst; }
    cScrScriptInfo *Search(const char *pszClassName) const;
    void Prepend(cScrScriptInfo *info);
    void Remove(cScrScriptInfo *info);

    HRESULT Connect();
    HRESULT Disconnect();
    void DispatchBeginScripts();
    void DispatchEndScripts();
    int CountUninitialized();
    void SetInfoFlags(int iFlags);
    void SaveScrInfo(tPersistIOFunc pfnIO, void *pContextIO);

private:
    cScrScriptInfo *m_pFirst;
    cScrScriptInfo *m_pLast;
    ObjID m_ObjId;
};

// A script of an object that is to get its BeginScript (0x24 bytes).
struct sScrObjFilterTag {
    char m_Class[kScrMaxClassName + 1];
    ObjID m_obj;
};

class cScrObjFilter {
public:
    void Clear() { m_Data.SetSize(0); }
    void Add(const sScrObjFilterTag &tag) { m_Data.Append(tag); }
    int Find(cScrObj *obj);

private:
    cDynArray<sScrObjFilterTag> m_Data;
};

struct cScrObjHashFuncs {
    static uint Hash(int objId) { return HashPtr((const void *)(long)objId); }
    static BOOL IsEqual(int a, int b) { return a == b; }
};

class cScrObjsTable : public cHashSet<cScrObj *, int, cScrObjHashFuncs> {
public:
    ~cScrObjsTable() { DestroyAll(); }

    void DisconnectAll();
    void ConnectAll();
    void DispatchBeginScriptsAll();
    void DispatchBeginScriptsFiltered(cScrObjFilter *filter);
    void DispatchEndScriptsAll();
    int CountUninitializedAll();
    void SetInfoFlagsAll(int iFlags);
    void SaveScrInfo(tPersistIOFunc pfnIO, void *pContextIO);
    // Deletes the objects and their script infos (not their scripts).
    void DestroyAll();
    void RemoveObj(cScrObj *obj) { RemoveByKey(obj->GetObjID()); }

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const
    {
        return (tHashSetKey)(long)((cScrObj *)node)->GetObjID();
    }
};

struct sScrDatum : public sScrDatumTag, public sPersistent {
    sScrDatum()
    {
        objId = 0;
        pszClass = NULL;
        pszName = NULL;
    }
    sScrDatum(const sScrDatumTag *tag);
    virtual ~sScrDatum();

    PERSIST_DECLARE_PERSISTENT();

    cMultiParm value;
};

struct cScriptsDataHash {
    static uint Hash(const sScrDatumTag *tag) { return HashString(tag->pszName) ^ HashPtr((const void *)(long)tag->objId); }
    static BOOL IsEqual(const sScrDatumTag *a, const sScrDatumTag *b)
    {
        return a->objId == b->objId && strcmp(a->pszName, b->pszName) == 0 && strcmp(a->pszClass, b->pszClass) == 0;
    }
};

class cScriptsData : public cHashSet<sScrDatum *, const sScrDatumTag *, cScriptsDataHash> {
public:
    ~cScriptsData() { DestroyAll(); }

    // Dromed.exe 0x0062CFF0
    void DestroyAll();
    void RemoveDatum(sScrDatum *datum) { RemoveByKey(static_cast<const sScrDatumTag *>(datum)); }

protected:
    // Dromed.exe 0x0062CFD0
    virtual tHashSetKey GetKey(tHashSetNode node) const
    {
        return (tHashSetKey) static_cast<const sScrDatumTag *>((sScrDatum *)node);
    }
};

#endif
