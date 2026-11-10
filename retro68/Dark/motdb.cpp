// Thief PPC: the motion database (motion\motdb.cpp) and its load
// (motmngr.cpp MotionManagerLoad), read side.
//
// MotionManagerLoad (Dromed.exe 0x00536350): motiondb.bin from the
// current directory (then resname_base's mschema\), block "MotDBase"
// version 1.8: the motion set (motset.cpp), then the database
// (cMotionDatabase::Load 0x005357B0): the archetype name map, the tag name
// map, the actor count u32, the fancy tag database with one tree per
// actor type (fcytagdb.cpp), the schema count u32 and the schemas
// (motschem.cpp).
//
// The original turns the database's tag tokens into the game's global
// tag tokens after loading (Swizzle with the tag name map); the port keeps
// the database's own tokens and turns the names it asks for into them
// (MotionDatabaseTagToken), which gives the same matches.
//
// GetBestMatch (0x005354B0, kMMT_AbsoluteBest): of the matches, the first
// one with the highest weight.

#include "motdb.h"

#include <stdlib.h>

#include "cfgtool.h"
#include "tagfile.h"

int MotionSetLoad(cBlockReader *r, cZipStorage *archive);
void MotionSetClose(void);
int MotionSchemaLoad(cMotionSchema *s, cBlockReader *r);

static cNameMap s_ArchNames, s_TagNames;
static cFancyTagDatabase s_Database;
static cMotionSchema *s_pSchema;
static int s_nSchemas, s_nActors;

static int Load(cBlockReader *r)
{
    int i, n;

    if (!s_ArchNames.Load(r) || !s_TagNames.Load(r))
        return FALSE;
    s_nActors = (int)r->U32();
    if (!r->ok || s_nActors < 0 || s_nActors > 64 || !s_Database.Load(r, s_nActors))
        return FALSE;
    n = (int)r->U32();
    if (!r->ok || n < 0 || n > 65536)
        return FALSE;
    s_pSchema = (cMotionSchema *)f_malloc(sizeof(cMotionSchema) * (n ? n : 1));
    memset(s_pSchema, 0, sizeof(cMotionSchema) * (n ? n : 1));
    for (i = 0; i < n; ++i) {
        s_nSchemas = i + 1;
        if (!MotionSchemaLoad(&s_pSchema[i], r))
            return FALSE;
    }
    return TRUE;
}

int MotionManagerLoad(cZipStorage *motions)
{
    TagFileTag tag;
    TagVersion version = { 1, 8 };
    ITagFile *file;
    char path[256];
    uchar *data;
    ulong size;
    int ok;

    MotionManagerClose();
    file = TagFileOpen("motiondb.bin", kTagOpenRead);
    if (file == NULL && find_file_in_config_path(path, "mschema/motiondb.bin", "resname_base"))
        file = TagFileOpen(path, kTagOpenRead);
    if (file == NULL) {
        ThiefLogAlways("motdb: unable to load motion database");
        return FALSE;
    }
    memset(&tag, 0, sizeof(tag));
    strcpy(tag.label, "MotDBase");
    if (file->OpenBlock(&tag, &version) != 0 || version.major != 1 || version.minor != 8) {
        ThiefLogAlways("motdb: no MotDBase 1.8 block");
        file->Release();
        return FALSE;
    }
    size = file->TellFromEnd();
    data = (uchar *)f_malloc(size ? size : 1);
    ok = size && file->Read((char *)data, (int)size) == (long)size;
    file->CloseBlock();
    file->Release();
    if (ok) {
        cBlockReader r(data, size);

        ok = MotionSetLoad(&r, motions) && Load(&r);
        if (ok && r.p != r.end)
            ThiefLogAlways("motdb: %ld bytes left in MotDBase", (long)(r.end - r.p));
    }
    f_free(data);
    if (!ok) {
        ThiefLogAlways("motdb: motion database is broken");
        MotionManagerClose();
        return FALSE;
    }
    ThiefLog("motdb: %d actor types, %d tags, %d schemas", s_nActors, s_TagNames.count, s_nSchemas);
    return TRUE;
}

void MotionManagerClose(void)
{
    int i;

    MotionSetClose();
    for (i = 0; i < s_nSchemas; ++i)
        if (s_pSchema[i].motions)
            f_free(s_pSchema[i].motions);
    if (s_pSchema)
        f_free(s_pSchema);
    s_pSchema = NULL;
    s_nSchemas = s_nActors = 0;
    s_Database.Clear();
    s_ArchNames.Clear();
    s_TagNames.Clear();
}

int MotionDatabaseTagToken(const char *name)
{
    return s_TagNames.IDFromName(name);
}

const cMotionSchema *MotionDatabaseGetBestMatch(int actor, sTagDBInputTag *in, int n)
{
    cTagDBOutput out;
    int i, best = -1;
    float weight = -1.0f;

    if (!s_Database.GetMatches(actor, in, n, &out) || out.count == 0)
        return NULL;
    for (i = 0; i < out.count; ++i)
        if (out.items[i].weight > weight) {
            best = i;
            weight = out.items[i].weight;
        }
    i = (int)out.items[best].data;
    return i >= 0 && i < s_nSchemas ? &s_pSchema[i] : NULL;
}
