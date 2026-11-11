// Thief PPC: src\object\propnull.h: the property that stands in for a
// missing one (ID -1). The property manager keeps it at index 0 and in
// the slots of deleted properties, and returns it for unknown names/IDs.
#ifndef PROPNULL_H
#define PROPNULL_H

#include "property.h"

class cNullProperty : public IProperty {
public:
    cNullProperty() : m_nRefs(1) {}
    virtual ~cNullProperty() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    virtual const sPropertyDesc *Describe();
    virtual PropertyID GetID() { return PROPID_NULL; }      // Dromed.exe 0x004F6E60
    virtual const sPropertyTypeDesc *DescribeType();
    virtual HRESULT Create(ObjID) { return E_FAIL; }          // Dromed.exe 0x004F6E70
    virtual HRESULT Copy(ObjID, ObjID) { return E_FAIL; }     // Dromed.exe 0x004F6E80
    virtual HRESULT Delete(ObjID) { return E_FAIL; }
    virtual int IsRelevant(ObjID) { return FALSE; }           // Dromed.exe 0x004F6EA0
    virtual int IsSimplyRelevant(ObjID) { return FALSE; }
    virtual int Touch(ObjID) { return FALSE; }
    virtual void Notify(ePropertyNotifyMsg, PropNotifyData) {} // Dromed.exe 0x004F6E90
    virtual PropListenerHandle Listen(PropertyListenMsgSet, PropertyListenFunc, PropListenerData)
    {
        return 0;                                              // Dromed.exe 0x004F6EB0
    }
    virtual HRESULT Unlisten(PropListenerHandle) { return S_OK; }
    virtual void IterStart(sPropertyObjIter *) {}             // Dromed.exe 0x004F6EC0
    virtual int IterNext(sPropertyObjIter *, ObjID *) { return FALSE; } // Dromed.exe 0x004F6ED0
    virtual void IterStop(sPropertyObjIter *) {}

private:
    ulong m_nRefs;
};

#endif
