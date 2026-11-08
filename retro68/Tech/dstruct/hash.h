// Thief PPC: x:\prj\tech\libsrc\dstruct\hash.h. Open-addressed hash
// table of fixed-size elements: a status byte per slot (empty, deleted,
// full), prime table sizes, probe step 2^(hash mod log2(size)); grows to
// twice the size when more than 80 % full.
#ifndef HASH_H
#define HASH_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*Equfunc)(void *data1, void *data2);
typedef int (*Hashfunc)(void *data);
typedef bool (*HashIterFunc)(void *elem, void *data);

typedef struct _hashtable {
    int size;
    int sizelog2;
    int elemsize;
    int fullness;
    Equfunc efunc;
    Hashfunc hfunc;
    char *statvec;
    char *vec;
} Hashtable;

errtype hash_init(Hashtable *h, int elemsize, int vecsize, Hashfunc hfunc, Equfunc efunc);
errtype hash_copy(Hashtable *target, Hashtable *source);
errtype hash_set(Hashtable *h, void *elem);
errtype hash_insert(Hashtable *h, void *elem);
errtype hash_delete(Hashtable *h, void *elem);
errtype hash_lookup(Hashtable *h, void *elem, void **result);
errtype hash_iter(Hashtable *h, HashIterFunc ifunc, void *data);
errtype hash_destroy(Hashtable *h);

#ifdef __cplusplus
}
#endif

#endif
