// Thief PPC: x:\prj\tech\libsrc\namedres\resstr.h: a string resource
// (.str), the strings of a table by name (resstr.cpp).
//
// The text format (re/formats/str.md): entries name: "text", comments
// // and /* */, a name of letters, digits and '_' (at most 64), escapes
// \n \t, a backslash before the line's end continues the text. Names are
// looked up case-insensitively.
//
// Port: the class is the resource's parsed data (1.37's LoadData result:
// the index and the text block) without the resource system around it
// (IRes, IStringRes; no lock counts, no LRU cache). The stand-in binder
// (StandInBindStringRes, Dark/UnportedPanels.cpp) makes and keeps them.
#ifndef RESSTR_H
#define RESSTR_H

#include "hashpp.h"
#include "lg.h"

struct IStoreStream;

class cStringResource {
public:
    cStringResource();
    ~cStringResource();

    // Dromed.exe 0x006483A0 (LoadData): the stream's entries; FALSE when
    // the stream cannot be read.
    BOOL Load(IStoreStream *stream);
    // The same from text in memory (size bytes).
    void Parse(const char *text, long size);

    // Dromed.exe 0x006488A0: the string, NULL when the table has none of
    // the name. Valid until the resource goes.
    const char *StringLock(const char *name) const;
    // Dromed.exe 0x00648940
    void StringUnlock(const char *) const {}
    // Dromed.exe 0x00648950: at most size - 1 characters into buf (""
    // and FALSE when there is none).
    BOOL StringExtract(const char *name, char *buf, int size) const;

    int Count() const { return m_Index.nElems(); }

private:
    struct sReader;

    // Dromed.exe 0x00647ED0, 0x00647F20, 0x00647FF0
    static BOOL SkipLine(sReader *in);
    static BOOL SkipWhitespace(sReader *in);
    static BOOL GetStrName(sReader *in, char *name);
    void AddChar(long *length, char c);

    cHashTable<const char *, long, cCaselessStringHashFunctions> m_Index; // name -> offset in m_pText
    char *m_pText;
    long m_nSize;      // bytes allocated
};

#endif
