// Thief PPC: src\object\linkdb.cpp: the shared link databases.

#include "linkdb.h"

#include "linkboth.h"
#include "linkqdb.h"
#include "lnkbyobj.h"

LinkDatabases *LinkDatabases::gm_pDBs;

LinkDataTable::~LinkDataTable()
{
    tHashSetHandle handle;
    sLinkDataNode *node, *next;

    for (node = GetFirst(handle); node != NULL; node = next) {
        next = GetNext(handle);
        delete[] (char *)node;
    }
}

class RealLinkDatabases : public LinkDatabases {
public:
    RealLinkDatabases();
    virtual ~RealLinkDatabases();

    // Dromed.exe 0x004E9D50
    virtual LinkDataTable &DataTable() { return m_DataTable; }
    // Dromed.exe 0x004E9D60
    virtual ILinkQueryDatabase *ByObjQDB()
    {
        m_pByObjQDB->AddRef();
        return m_pByObjQDB;
    }
    // Dromed.exe 0x004E9D80
    virtual ILinkQueryDatabase *ToObjQDB()
    {
        m_pToObjQDB->AddRef();
        return m_pToObjQDB;
    }
    // Dromed.exe 0x004E9DA0
    virtual ILinkQueryDatabase *BothObjQDB()
    {
        m_pBothObjQDB->AddRef();
        return m_pBothObjQDB;
    }

private:
    LinksByObj m_ByObj;                    // +0x04
    LinksByObj m_ToObj;                    // +0x24
    cBothObjTable m_BothObj;               // +0x44
    LinkDataTable m_DataTable;             // +0x64
    // Deleted through the destructor slot (0x28), whatever holds them.
    cBaseLinkQueryDatabase *m_pByObjQDB;   // +0x7C
    cBaseLinkQueryDatabase *m_pToObjQDB;   // +0x80
    cBaseLinkQueryDatabase *m_pBothObjQDB; // +0x84
};

// Part of Dromed.exe 0x004E9C50
RealLinkDatabases::RealLinkDatabases()
    : m_pByObjQDB(new cFromObjQueryDatabase(&m_ByObj)), m_pToObjQDB(new cToObjQueryDatabase(&m_ToObj)),
      m_pBothObjQDB(new cBothKnownQueryDatabase(&m_BothObj))
{
}

// Dromed.exe 0x004E9DC0: the databases go whatever else holds them, then
// the tables.
RealLinkDatabases::~RealLinkDatabases()
{
    delete m_pByObjQDB;
    delete m_pToObjQDB;
    delete m_pBothObjQDB;
}

// Dromed.exe 0x004E9C50
LinkDatabases *MakeLinkDatabases()
{
    return new RealLinkDatabases;
}

// Dromed.exe 0x004E9EC0
ILinkQueryDatabase *CreateKnownSourceLinkQueryDatabase()
{
    return new cFromObjQueryDatabase(NULL);
}

// Dromed.exe 0x004E9EE0
ILinkQueryDatabase *CreateKnownDestLinkQueryDatabase()
{
    return new cToObjQueryDatabase(NULL);
}

// Dromed.exe 0x004E9F00
ILinkQueryDatabase *SharedKnownSourceLinkQueryDatabase()
{
    return LinkDatabases::DBs()->ByObjQDB();
}

// Dromed.exe 0x004E9F10
ILinkQueryDatabase *SharedKnownDestLinkQueryDatabase()
{
    return LinkDatabases::DBs()->ToObjQDB();
}

// Dromed.exe 0x004E9F20
ILinkQueryDatabase *SharedBothKnownLinkQueryDatabase()
{
    return LinkDatabases::DBs()->BothObjQDB();
}
