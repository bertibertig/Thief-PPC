// Thief PPC: src\framewrk\filevar.h: file variables, global structures
// saved in one block of the mission, the game system or the campaign.
// Every variable registers itself on construction; the file variable
// loop client hands the database messages to the variables of each
// file. 1.37's cFileVarBase is 16 bytes (vtable, block, size, desc);
// the slots are 0 destructor, 1 Reset, 2 Update.
#ifndef FILEVAR_H
#define FILEVAR_H

#include "dlist.h"
#include "looptype.h"
#include "tagfile.h"

enum eWhichVarFile {
    kMissionVar = 0,
    kGameSysVar = 1,
    kCampaignVar = 2
};

struct sFileVarDesc {
    eWhichVarFile file;            // +0x00
    TagFileTag tag;                // +0x04
    const char *friendly_name;     // +0x10, editor
    const char *type;              // +0x14, struct description (editor)
    TagVersion version;            // +0x18, written and expected
    TagVersion last_good_version;  // +0x20, oldest that loads
    const char *game;              // +0x28, NULL: every game
    // Port addition: the block's field layout for the byte swap
    // (DataOpsSwapLE); NULL leaves the block as read.
    const char *layout;
};

class cFileVarBase;
typedef cSimpleDList<cFileVarBase *> cFileVarList;

class cFileVarBase {
public:
    cFileVarBase();
    virtual ~cFileVarBase();
    // Back to the default value (zeros).
    virtual void Reset();
    // After a load or a default build.
    virtual void Update() {}

    static cFileVarList *AllFileVars();
    void DatabaseMsg(ulong msg, ITagFile *file);
    const sFileVarDesc *Desc() const { return m_pDesc; }

protected:
    int SetupFile(ITagFile *file);
    void CleanupFile(ITagFile *file);

    void *m_pBlock;              // +0x04
    int m_nSize;                 // +0x08
    const sFileVarDesc *m_pDesc; // +0x0C
};

template <class TYPE, const sFileVarDesc *DESC>
class cFileVar : public TYPE, public cFileVarBase {
public:
    cFileVar()
    {
        m_pDesc = DESC;
        m_nSize = sizeof(TYPE);
        m_pBlock = (TYPE *)this;
    }
};

// The loop client's ID and description (a singleton client).
DECLARE_LG_GUID(LOOPID_FileVar);
extern sLoopClientDesc FileVarClientDesc;

#endif
