// Thief PPC: src\object\strprop.cpp: string properties and the ops of their
// values. On disk a value is its length with the terminator (u32) and the
// text; files older than ops version 0x11 hold the text alone, in a block
// of the version's size.

#include "strprop.h"

#include "dataops_.h"
#include "thief_platform.h"

// Port: cAnsiStr assignment.
void cPropString::Assign(const char *value)
{
    ulong size = strlen(value) + 1;

    if (text == value)
        return;
    if (size > alloc) {
        free(text);
        text = (char *)malloc(size);
        alloc = size;
    }
    memcpy(text, value, size);
}

// cClassDataOps<cAnsiStr> with cStringDataOps's file format (vtable
// 0x00687D88, flags 0: a new value is the empty string).
class cStringDataOps : public cBaseDataOps {
public:
    // Dromed.exe 0x004F74F0
    virtual sDatum New() { return sDatum(new cPropString); }
    // Dromed.exe 0x004F7540
    virtual sDatum CopyNew(sDatum value)
    {
        cPropString *string = new cPropString;

        string->Assign(((cPropString *)value.value)->text);
        return sDatum(string);
    }
    // Dromed.exe 0x004F7580
    virtual HRESULT Delete(sDatum value)
    {
        delete (cPropString *)value.value;
        return S_OK;
    }
    // Dromed.exe 0x004F75B0
    virtual HRESULT Copy(sDatum *target, sDatum source)
    {
        if (target->value != source.value)
            ((cPropString *)target->value)->Assign(((cPropString *)source.value)->text);
        return S_OK;
    }
    virtual long BlockSize(sDatum) { return -1; }
    // Dromed.exe 0x004F7360
    virtual int Version() { return 0x11; }
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version);
    virtual HRESULT Write(sDatum value, IDataOpsFile *file);
    virtual void OnFinalRelease() {}
};

// Dromed.exe 0x004F73A0
HRESULT cStringDataOps::Read(sDatum *value, IDataOpsFile *file, int version)
{
    uchar header[4];
    ulong size = version;
    char *buffer;

    if (value->value == NULL)
        value->value = new cPropString;
    if (version > 0x10) {
        file->Read(header, sizeof(header));
        size = ThiefReadLE32(header);
    }
    buffer = (char *)malloc(size + 1);
    file->Read(buffer, size);
    // 1.37 writes the terminator at size - 1 even for an empty block.
    buffer[size > 0 ? size - 1 : 0] = '\0';
    ((cPropString *)value->value)->Assign(buffer);
    free(buffer);
    return S_OK;
}

// Dromed.exe 0x004F7440
HRESULT cStringDataOps::Write(sDatum value, IDataOpsFile *file)
{
    const char *text = ((cPropString *)value.value)->text;
    ulong size = strlen(text) + 1;
    uchar header[4];

    ThiefWriteLE32(header, size);
    file->Write(header, sizeof(header));
    file->Write(text, size);
    return S_OK;
}

// Dromed.exe 0x007E0CE8
static cStringDataOps gStringOps;

IDataOps *StringDataOps()
{
    return &gStringOps;
}

typedef cStringPropertyExtensions<IStringProperty, &IID_IStringProperty> cStringProperty;

// Dromed.exe 0x004F7480
IStringProperty *CreateStringProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cStringProperty *prop = new cStringProperty(desc, store);

    prop->SetStoreOps(&gStringOps);
    SafeRelease(store);
    return prop;
}
