// Thief PPC: x:\prj\tech\libsrc\dstruct\hash.c.

#include "hash.h"

#define HASH_EMPTY 0
#define HASH_DELETED 1
#define HASH_FULL 2

// Dromed.exe 0x00664870
static int hashlog2(int x)
{
    if (x < 2)
        return 0;
    return hashlog2(x / 2) + 1;
}

// Dromed.exe 0x00664890: base^exp mod m, with the original's 32-bit
// wrap-around in the products.
static uint expmod(int base, uint exp, uint m)
{
    uint half;

    if (exp == 0)
        return 1;
    if ((int)exp % 2 == 0) {
        half = expmod(base, (uint)((int)exp / 2), m);
        return half * half % m;
    }
    return expmod(base, exp - 1, m) * (uint)base % m;
}

// Dromed.exe 0x00664900: Fermat test with tries random witnesses (MSVC
// rand(), so the game's random sequence moves on like the original's).
static bool is_fermat_prime(uint n, uint tries)
{
    uint i;
    int witness;

    if (n < 3)
        return FALSE;
    for (i = 0; i < tries; ++i) {
        witness = (int)((uint)ThiefRand() % (n - 2) + 2);
        if ((int)expmod(witness, n, n) != witness)
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x00664A00: trial division up to 900, Fermat above.
static bool is_prime(uint n)
{
    uint divisor;

    if (n > 900)
        return is_fermat_prime(n, 30);
    if (n <= 3)
        return TRUE;
    for (divisor = 2; divisor * divisor <= n; ++divisor)
        if (n % divisor == 0)
            return FALSE;
    return TRUE;
}

// Dromed.exe 0x00664960
errtype hash_init(Hashtable *h, int elemsize, int vecsize, Hashfunc hfunc, Equfunc efunc)
{
    int i;

    while (!is_prime((uint)vecsize))
        ++vecsize;
    h->elemsize = elemsize;
    h->size = vecsize;
    h->sizelog2 = hashlog2(vecsize);
    h->fullness = 0;
    h->hfunc = hfunc;
    h->efunc = efunc;
    h->statvec = (char *)f_malloc(vecsize);
    if (h->statvec == NULL)
        return ERR_NOMEM;
    for (i = 0; i < vecsize; ++i)
        h->statvec[i] = HASH_EMPTY;
    h->vec = (char *)f_malloc(vecsize * elemsize);
    return h->vec != NULL ? OK : ERR_NOMEM;
}

// Dromed.exe 0x00664A50
errtype hash_copy(Hashtable *target, Hashtable *source)
{
    *target = *source;
    target->statvec = (char *)f_malloc(target->size);
    if (target->statvec == NULL)
        return ERR_NOMEM;
    target->vec = (char *)f_malloc(target->size * target->elemsize);
    if (target->vec == NULL)
        return ERR_NOMEM;
    memcpy(target->vec, source->vec, target->size * target->elemsize);
    memcpy(target->statvec, source->statvec, target->size);
    return OK;
}

// Dromed.exe 0x00664B70: the slot holding an element equal to elem
// (TRUE), else the first empty slot of the probe sequence (FALSE).
static bool find_elem(Hashtable *h, void *elem, int *index)
{
    int hash = h->hfunc(elem);
    int slot = hash % h->size;
    int probes;

    for (probes = 0; probes < h->size && h->statvec[slot] != HASH_EMPTY; ) {
        if (h->statvec[slot] == HASH_FULL && h->efunc(elem, h->vec + slot * h->elemsize) == 0) {
            *index = slot;
            return TRUE;
        }
        ++probes;
        slot = ((1 << (hash % h->sizelog2)) + slot) % h->size;
        if (probes >= h->size) {
            *index = slot;
            return FALSE;
        }
    }
    *index = slot;
    return FALSE;
}

// Dromed.exe 0x00664C10: the first slot that is not full (deleted slots
// are reused), -1 when the table is full.
static int find_index(Hashtable *h, void *elem)
{
    int hash = h->hfunc(elem);
    int slot = hash % h->size;
    int probes = 0;

    while (probes < h->size && h->statvec[slot] == HASH_FULL) {
        ++probes;
        slot = ((1 << (hash % h->sizelog2)) + slot) % h->size;
    }
    return probes >= h->size ? -1 : slot;
}

// Dromed.exe 0x00664C70: rehash into a table of at least newsize slots.
static errtype grow(Hashtable *h, int newsize)
{
    char *oldvec = h->vec, *oldstat = h->statvec;
    int oldsize = h->size, i;
    char *vec, *stat;

    while (!is_prime((uint)newsize))
        ++newsize;
    vec = (char *)f_malloc(newsize * h->elemsize);
    if (vec == NULL)
        return ERR_NOMEM;
    stat = (char *)f_malloc(newsize);
    if (stat == NULL) {
        f_free(vec);
        return ERR_NOMEM;
    }
    h->vec = vec;
    h->statvec = stat;
    h->size = newsize;
    h->sizelog2 = hashlog2(newsize);
    h->fullness = 0;
    if (newsize > 0)
        memset(stat, HASH_EMPTY, newsize);
    for (i = 0; i < oldsize; ++i)
        if (oldstat[i] == HASH_FULL)
            hash_insert(h, oldvec + i * h->elemsize);
    f_free(oldvec);
    f_free(oldstat);
    return OK;
}

// Dromed.exe 0x00664AE0: insert or overwrite the equal element. A
// replaced element still counts once more towards fullness (as in the
// original), which only makes the table grow sooner.
errtype hash_set(Hashtable *h, void *elem)
{
    int slot;

    if (h->fullness * 100 / h->size > 80)
        grow(h, h->size * 2);
    if (!find_elem(h, elem, &slot))
        slot = find_index(h, elem);
    memcpy(h->vec + slot * h->elemsize, elem, h->elemsize);
    h->statvec[slot] = HASH_FULL;
    ++h->fullness;
    return OK;
}

// Dromed.exe 0x00664D80: insert without looking for an equal element.
errtype hash_insert(Hashtable *h, void *elem)
{
    int slot;

    if (h->fullness * 100 / h->size > 80)
        grow(h, h->size * 2);
    slot = find_index(h, elem);
    memcpy(h->vec + slot * h->elemsize, elem, h->elemsize);
    h->statvec[slot] = HASH_FULL;
    ++h->fullness;
    return OK;
}

// Dromed.exe 0x00664DF0
errtype hash_delete(Hashtable *h, void *elem)
{
    int slot;

    if (!find_elem(h, elem, &slot))
        return ERR_NOEFFECT;
    h->statvec[slot] = HASH_DELETED;
    return OK;
}

// Dromed.exe 0x00664E30
errtype hash_lookup(Hashtable *h, void *elem, void **result)
{
    int slot;

    if (find_elem(h, elem, &slot)) {
        *result = h->vec + slot * h->elemsize;
        return OK;
    }
    *result = NULL;
    return OK;
}

// Dromed.exe 0x00664E80: until ifunc returns TRUE.
errtype hash_iter(Hashtable *h, HashIterFunc ifunc, void *data)
{
    int i;

    for (i = 0; i < h->size; ++i)
        if (h->statvec[i] == HASH_FULL && ifunc(h->vec + i * h->elemsize, data))
            break;
    return OK;
}

// Dromed.exe 0x00664ED0
errtype hash_destroy(Hashtable *h)
{
    h->size = 0;
    h->fullness = 0;
    f_free(h->statvec);
    f_free(h->vec);
    return OK;
}
