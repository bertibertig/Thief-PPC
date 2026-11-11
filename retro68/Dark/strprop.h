// Thief PPC: src\object\strprop.h: string properties. A value is a string
// object (cAnsiStr in 1.37, whose first member is the text); the typed
// slots take and give the text.
#ifndef STRPROP_H
#define STRPROP_H

#include "propert_.h"
#include "propface.h"

// The value of a string property: the text and the size of its buffer.
// Assigning keeps the buffer when the new text fits, as cAnsiStr does,
// so a pointer to the text stays valid across a change to a shorter one.
struct cPropString {
    char *text;
    ulong alloc;

    cPropString() : text(NULL), alloc(0) { Assign(""); }
    ~cPropString() { free(text); }
    void Assign(const char *value);
};

// cStringPropertyExtensions<cGenericProperty<IFACE, IID, cAnsiStr *>>.
template <class IFACE, const GUID *IID>
class cStringPropertyExtensions : public cProperty<IFACE, IID> {
public:
    cStringPropertyExtensions(const sPropertyDesc *desc, IPropertyStore *store) : cProperty<IFACE, IID>(desc, store)
    {
    }

    // e.g. Dromed.exe 0x004F82E0: through a temporary string object.
    virtual HRESULT Set(ObjID obj, const char *value)
    {
        cPropString string;

        string.Assign(value);
        return cStoredProperty::Set(obj, sDatum(&string));
    }
    // e.g. Dromed.exe 0x004F8330
    virtual int TouchValue(ObjID obj, const char *value)
    {
        cPropString string;
        sDatum datum(&string);

        string.Assign(value);
        return cStoredProperty::Touch(obj, &datum);
    }
    // e.g. Dromed.exe 0x004F8230: the donor's when obj has none.
    virtual int Get(ObjID obj, const char **value)
    {
        sDatum datum;
        ObjID donor;
        int found = this->m_pStore->Get(obj, &datum);

        if (!found) {
            donor = this->GetDonor(obj);
            if (donor != OBJ_NULL)
                found = this->m_pStore->Get(donor, &datum);
        }
        if (found)
            *value = ((cPropString *)datum.value)->text;
        return found;
    }
    // e.g. Dromed.exe 0x004F82A0
    virtual int GetSimple(ObjID obj, const char **value)
    {
        sDatum datum;

        if (!this->m_pStore->Get(obj, &datum))
            return FALSE;
        *value = ((cPropString *)datum.value)->text;
        return TRUE;
    }
    // e.g. Dromed.exe 0x0042F0D0
    virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, const char **value)
    {
        sDatum datum;

        if (!this->m_pStore->IterNext(iter, next, &datum))
            return FALSE;
        if (value != NULL)
            *value = ((cPropString *)datum.value)->text;
        return TRUE;
    }
};

// strprop.cpp: the ops of string values (Dromed.exe 0x007E0CE8).
IDataOps *StringDataOps();

#endif
