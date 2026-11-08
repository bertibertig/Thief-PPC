// Thief PPC: x:\prj\tech\libsrc\lg\hashfns.cpp, the string hashes of the
// tech libraries' hash tables (config, cHashTable, cHashSet).
#ifndef HASHFNS_H
#define HASHFNS_H

#ifdef __cplusplus
extern "C" {
#endif

unsigned HashString(const char *string);
unsigned HashStringCaseless(const char *string);

#ifdef __cplusplus
}
#endif

#endif
