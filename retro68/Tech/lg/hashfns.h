// Thief PPC: x:\prj\tech\libsrc\lg\hashfns.cpp, the hashes of the tech
// libraries' hash tables (config, cHashTable, cHashSet).
#ifndef HASHFNS_H
#define HASHFNS_H

struct _GUID;

#ifdef __cplusplus
extern "C" {
#endif

unsigned HashString(const char *string);
unsigned HashStringCaseless(const char *string);
// The same Pearson pair over a GUID's 16 bytes, a pointer's 4 and any
// block of bytes.
unsigned HashGUID(const struct _GUID *guid);
unsigned HashPtr(const void *pointer);
unsigned HashThing(const void *thing, int size);

#ifdef __cplusplus
}
#endif

#endif
