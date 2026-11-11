// Thief PPC: src\object\iobjsys.h and objsys.h: the object system, the
// aggregate member that hands out object IDs (vtable 0x00672AE0 in
// Dromed.exe, slots 0x0C..0x98). 1.37 has no ActiveObjects; slot 0x50
// (PurgeObjects) only returns S_OK, and the proxy/host slots at the end
// come from the shared tree's network support.
#ifndef IOBJSYS_H
#define IOBJSYS_H

#include "objquery.h"

DECLARE_LG_GUID(IID_IObjectSystem);

struct IProperty;

struct IObjectSystem : public IUnknown {
    // An object from an archetype, or a clone of a concrete object.
    virtual ObjID Create(ObjID archetype, eObjConcreteness concrete) = 0;
    // Create in two steps, so properties can be set before the rest of
    // the engine hears of the object.
    virtual ObjID BeginCreate(ObjID archetype, eObjConcreteness concrete) = 0;
    virtual HRESULT EndCreate(ObjID obj) = 0;
    virtual HRESULT Destroy(ObjID obj) = 0;
    // Copies the donors and clonable properties of from onto to.
    virtual HRESULT CloneObject(ObjID to, ObjID from) = 0;
    virtual HRESULT Reset() = 0;
    virtual int Exists(ObjID obj) = 0;
    virtual HRESULT NameObject(ObjID obj, const char *name) = 0;
    virtual const char *GetName(ObjID obj) = 0;
    virtual ObjID GetObjectNamed(const char *name) = 0;
    virtual HRESULT SetObjTransience(ObjID obj, int transient) = 0;
    virtual int ObjIsTransient(ObjID obj) = 0;
    virtual HRESULT SetObjImmobility(ObjID obj, int immobile) = 0;
    virtual int ObjIsImmobile(ObjID obj) = 0;
    virtual IObjectQuery *Iter(eObjConcreteness which) = 0;
    virtual IProperty *GetCoreProperty(eObjSysProperty which) = 0;
    virtual HRESULT DatabaseNotify(eObjNotifyMsg msg, ObjNotifyData data) = 0;
    virtual HRESULT PurgeObjects() = 0;
    virtual tObjListenerHandle Listen(sObjListenerDesc *desc) = 0;
    virtual HRESULT Unlisten(tObjListenerHandle handle) = 0;
    virtual ObjID MaxObjID() = 0;
    virtual ObjID MinObjID() = 0;
    // While locked, Destroy only queues; the last Unlock destroys.
    virtual HRESULT Lock() = 0;
    virtual HRESULT Unlock() = 0;
    virtual int IsObjSavePartition(ObjID obj, eObjPartition partition) = 0;
    virtual int IsObjLoadPartition(ObjID obj, eObjPartition partition) = 0;
    virtual eObjPartition ObjDefaultPartition(ObjID obj) = 0;
    virtual ObjID RemapOnLoad(ObjID obj) = 0;
    virtual HRESULT SetSubPartitionFilter(eObjPartition subpartition, const sObjPartitionFilter *filter) = 0;
    virtual void ObjRegisterProxy(ObjID host, short hostObj, ObjID proxy) = 0;
    virtual int ObjIsProxy(ObjID obj) = 0;
    virtual int ObjHostedHere(ObjID obj) = 0;
    virtual ObjID ObjGetProxy(ObjID host, short hostObj) = 0;
    virtual ObjID ObjHostPlayer(ObjID obj) = 0;
    virtual short ObjHostObjID(ObjID obj) = 0;
    virtual void ObjHostInfo(ObjID obj, ObjID *host, short *hostObj) = 0;
};

HRESULT ObjectSystemCreate();

// The C helpers of objsys.h.
ObjID BeginObjectCreate(ObjID archetype, eObjConcreteness concrete);
void EndObjectCreate(ObjID obj);
int ObjectExists(ObjID obj);

#endif
