// Thief PPC: x:\prj\tech\libsrc\script\scrpttyp.h: the script system's
// string type and the print function the scripts get.
//
// cScrStr is one malloc'ed char * (4 bytes; sScrTimerMsg::name at +0x38
// of the message in 1.37), never NULL: the empty string is malloc(1).
// Assignment frees and duplicates.
#ifndef SCRPTTYP_H
#define SCRPTTYP_H

#include <stdlib.h>
#include <string.h>

#include "multparm.h"

typedef int (*tScriptPrintFunc)(const char *pszFormat, ...);

class cScrStr {
public:
    cScrStr()
    {
        m_pszData = (char *)malloc(1);
        m_pszData[0] = 0;
    }
    cScrStr(const char *s) { m_pszData = Dup(s != NULL ? s : ""); }
    cScrStr(const cScrStr &s) { m_pszData = Dup(s.m_pszData); }
    ~cScrStr() { free(m_pszData); }

    operator const char *() const { return m_pszData; }

    const cScrStr &operator=(const char *s)
    {
        char *old = m_pszData;

        m_pszData = Dup(s != NULL ? s : "");
        free(old);
        return *this;
    }
    const cScrStr &operator=(const cScrStr &s) { return operator=(s.m_pszData); }

private:
    static char *Dup(const char *s)
    {
        char *p = (char *)malloc(strlen(s) + 1);

        strcpy(p, s);
        return p;
    }

    char *m_pszData;
};

// cScrVec: the script services' vector, an mxs_vector (12 bytes) with
// constructors (scrpttyp.h in 1.37's script headers).
class cScrVec : public mxs_vector {
public:
    cScrVec()
    {
        x = y = z = 0.0f;
    }
    cScrVec(float fx, float fy, float fz)
    {
        x = fx;
        y = fy;
        z = fz;
    }
    cScrVec(const mxs_vector &v)
    {
        x = v.x;
        y = v.y;
        z = v.z;
    }
};

#endif
