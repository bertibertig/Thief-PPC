// Thief PPC: src\sdesparm.cpp (Dromed.exe module sdesparm.obj): between a
// described structure's fields and the scripts' multiparms
// (sdesparm.h), for the property and link script services.

#include "sdesparm.h"

#include "appagg.h"
#include "sdestool.h"

// Dromed.exe 0x004CCB80: the tools, looked up once.
static IStructDescTools *SdescTools()
{
    static IStructDescTools *s_pTools;

    if (s_pTools == NULL)
        s_pTools = AppGetObj(IStructDescTools);
    return s_pTools;
}

// Dromed.exe 0x004CC970
cMultiParm GetParmFromField(const sFieldDesc *field, void *buf)
{
    long value;
    char *str;
    ulong len;
    float f;
    mxs_vector v;

    switch (field->type) {
    case kFieldTypeInt:
    case kFieldTypeShort:
    case kFieldTypeBits:
    case kFieldTypeEnum:
    case kFieldTypeFix:
        SdescTools()->GetIntegral(field, buf, &value);
        return cMultiParm((int)value);
    case kFieldTypeBool:
        SdescTools()->GetIntegral(field, buf, &value);
        return cMultiParm(value != 0 ? 1 : 0);
    case kFieldTypeVector:
        memcpy(&v, (char *)buf + field->offset, sizeof(v));
        return cMultiParm(v);
    case kFieldTypeFloat:
        memcpy(&f, (char *)buf + field->offset, sizeof(f));
        return cMultiParm(f);
    default: {
        cMultiParm result;

        len = field->size < 64 ? 64 : field->size;
        str = new char[len];
        str[0] = '\0';
        SdescTools()->UnparseField(field, buf, str, (int)len);
        result = str;
        delete[] str;
        return result;
    }
    }
}

// Dromed.exe 0x004CCBA0: the integral types from the parm's int (a
// string through atoi, a vector or nothing as 0), Vector from a vector
// parm (else zero), Float from the parm's float, the others from its text.
void SetFieldFromParm(const sFieldDesc *field, void *buf, const cMultiParm &val)
{
    float f;
    mxs_vector v;

    switch (field->type) {
    case kFieldTypeInt:
    case kFieldTypeBool:
    case kFieldTypeShort:
    case kFieldTypeBits:
    case kFieldTypeEnum:
    case kFieldTypeFix:
        SdescTools()->SetIntegral(field, val.type == kMT_Vector ? 0 : (int)val, buf);
        break;
    case kFieldTypeVector:
        if (val.type == kMT_Vector)
            v = *val.pVec;
        else
            memset(&v, 0, sizeof(v));
        memcpy((char *)buf + field->offset, &v, sizeof(v));
        break;
    case kFieldTypeFloat:
        f = val.type == kMT_Vector ? 0.0f : (float)val;
        memcpy((char *)buf + field->offset, &f, sizeof(f));
        break;
    default:
        SdescTools()->ParseField(field, (const char *)val, buf);
        break;
    }
}

// Dromed.exe 0x004CCDA0
void FillStructFromParams(const sStructDesc *sdesc, void *struc, cMultiParm **parms, int nparms)
{
    int n = sdesc->nfields < nparms ? sdesc->nfields : nparms;
    int i;

    for (i = 0; i < n; ++i)
        SetFieldFromParm(&sdesc->fields[i], struc, *parms[i]);
}
