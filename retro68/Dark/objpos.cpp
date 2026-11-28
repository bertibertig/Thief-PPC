// Thief PPC: src\object\objpos.cpp (Dromed.exe module objpos.obj): object
// positions, the "Position" property (objpos.h). The values sit in an
// array store over the concrete objects; the property keeps the objects
// whose position changed (a bit and a list) and the ones whose world
// references must be rebuilt, and ObjPosSynchronize hands the changed
// ones to the position listeners.
//
// Not reconstructed: the object references (refsys: ObjHasRefs,
// ObjUpdateLocs, ObjDelRefs; the port's renderer keeps its own object
// list, UnportedObjProps.cpp), the old missions' end-of-save poses
// (LoadEOSPoses 0x00427FC0, the "OBJECTS" block; miss1.mis has none),
// the renderer's hook portal_object_pos, the structure description for
// the editor (IStructDescTools) and the property's editor (slot 0x64 on
// the first Notify).

#include "objpos.h"

#include <string.h>

#include "dataops_.h"
#include "iobjsys.h"
#include "osysbase.h"
#include "proparry.h"
#include "propert_.h"
#include "propface.h"
#include "wrdb.h"

DEFINE_LG_GUID(IID_IPositionProperty, 0x347);
DECLARE_TYPED_PROPERTY(IPositionProperty, Position *);

// The size of a position in 1.37's memory and in the files.
enum { kPosSize = 22 };

// Dromed.exe 0x007BA480: the position a new value starts with.
static const Position kDefaultPos = { { { 0, 0, 0 }, 0, 0 }, { 0, 0, 0 } };

// The data ops of a position (vtable cPosOps).
class cPosOps : public cClassDataOps<Position> {
public:
    cPosOps() : cClassDataOps<Position>(kDataOpsZeroNew, "3l5w") {}

    // Dromed.exe 0x00428190
    virtual sDatum New()
    {
        Position *pos = new Position;

        *pos = kDefaultPos;
        return sDatum(pos);
    }
    // Dromed.exe 0x00428250, 0x00428260
    virtual long BlockSize(sDatum) { return kPosSize; }
    virtual int Version() { return kPosSize; }
    // Dromed.exe 0x004278A0: saved without cell and hint (they are found
    // again after the load).
    virtual HRESULT Write(sDatum value, IDataOpsFile *file)
    {
        Position copy = *(Position *)value.value;

        copy.loc.cell = copy.loc.hint = CELL_INVALID;
        DataOpsSwapLE(&copy, kPosSize, m_pszLayout);
        return file->Write(&copy, kPosSize) == kPosSize ? S_OK : E_FAIL;
    }
    virtual void OnFinalRelease() {}
};

// The store over [0, gMaxObjID) (cPosStore: only its destructor is its own).
class cPosStore : public cArrayPropertyStore<cPosOps> {
public:
    cPosStore() : cArrayPropertyStore<cPosOps>(0, gMaxObjID) {}

    // Dromed.exe 0x00427C30 and friends reach the values directly.
    Position *Value(ObjID obj) const
    {
        if (!InBounds(obj) || !InUse(obj))
            return NULL;
        return (Position *)Slot(obj).value;
    }
    int InRange(ObjID obj) const { return InBounds(obj); }
};

typedef cGenericProperty<IPositionProperty, &IID_IPositionProperty, Position *> cPosPropBase;

// Dromed.exe 0x006A9598
static const sPropertyDesc kPositionDesc = { "Position", 0x15, NULL, 1, 1, { NULL, NULL, NULL }, 0 };

class cPosProp : public cPosPropBase {
public:
    // Dromed.exe 0x00427720 (made in ObjPosInit)
    cPosProp(cPosStore *store)
        : cPosPropBase(&kPositionDesc, store), m_Reref(gMaxObjID), m_Changed(gMaxObjID), m_pChanged(NULL),
          m_pLastChanged(NULL), m_pListeners(NULL), m_pLastListener(NULL), m_pPosStore(store)
    {
    }
    // Dromed.exe 0x00427940
    virtual ~cPosProp()
    {
        sListenerNode *listener;

        while ((listener = m_pListeners) != NULL) {
            m_pListeners = listener->next;
            delete listener;
        }
        ResetChanged();
    }

    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "Position", sizeof(Position) };
        return &desc;
    }

    // Dromed.exe 0x00427F30
    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data)
    {
        ObjID obj = (ObjID)(long)data;

        switch (NOTIFY_MSG(msg)) {
        case kObjNotifyReset:
            ResetChanged();
            break;
        case kObjNotifyDelete:
            // ObjDelRefs(obj): the port has no references.
            break;
        case kObjNotifyBeginCreate:
            if (obj > OBJ_NULL)
                Create(obj);
            break;
        case kObjNotifyLoad:
            if (msg & kObjPartConcrete) {
                // LoadEOSPoses((ITagFile *)data) (not reconstructed)
                ResetChanged();
            }
            break;
        }
        cPosPropBase::Notify(msg, data);
    }

    // Dromed.exe 0x00427900: a change goes on the list (not the load's).
    virtual void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value)
    {
        if (msg & kListenPropLoad)
            return;
        if (obj > OBJ_NULL && (msg & kListenPropModify))
            AddChanged(obj);
        cStoredProperty::OnListenMsg(msg, obj, value);
    }

    // Dromed.exe 0x00427DB0
    void AddChanged(ObjID obj)
    {
        sChangedNode *node;

        if (m_Changed.IsSet(obj))
            return;
        m_Changed.Set(obj);
        node = new sChangedNode;
        node->obj = obj;
        node->next = NULL;
        if (m_pLastChanged != NULL)
            m_pLastChanged->next = node;
        else
            m_pChanged = node;
        m_pLastChanged = node;
        m_Reref.Set(obj);
    }

    // Dromed.exe 0x00427E80
    void ResetChanged()
    {
        sChangedNode *node;

        m_Changed.ClearAll();
        m_Reref.ClearAll();
        while ((node = m_pChanged) != NULL) {
            m_pChanged = node->next;
            delete node;
        }
        m_pLastChanged = NULL;
    }

    // Dromed.exe 0x00427C30: each changed object to every listener, in the
    // order of the changes.
    void SendChangeCalls()
    {
        sChangedNode *node;
        sListenerNode *listener;
        Position *pos;

        for (node = m_pChanged; node != NULL; node = node->next) {
            if ((pos = m_pPosStore->Value(node->obj)) == NULL)
                continue;
            // m_Reref: ObjUpdateLocs / ObjDelRefs (no references).
            for (listener = m_pListeners; listener != NULL; listener = listener->next)
                listener->func(node->obj, pos, listener->data);
        }
        ResetChanged();
    }

    // Dromed.exe 0x00427640
    void AddListener(ObjPosCB func, void *data)
    {
        sListenerNode *node = new sListenerNode;

        node->func = func;
        node->data = data;
        node->next = NULL;
        if (m_pLastListener != NULL)
            m_pLastListener->next = node;
        else
            m_pListeners = node;
        m_pLastListener = node;
    }

    void ClearReref(ObjID obj) { m_Reref.Clear(obj); }
    cPosStore *PosStore() const { return m_pPosStore; }

private:
    struct sChangedNode {
        sChangedNode *next;
        ObjID obj;
    };
    struct sListenerNode {
        sListenerNode *next;
        ObjPosCB func;
        void *data;
    };

    cPackedBoolSet m_Reref;          // +0xBC: references to rebuild
    cPackedBoolSet m_Changed;        // +0xC4
    sChangedNode *m_pChanged;        // +0xCC
    sChangedNode *m_pLastChanged;    // +0xD0
    sListenerNode *m_pListeners;     // +0xD4
    sListenerNode *m_pLastListener;  // +0xD8
    cPosStore *m_pPosStore;          // +0xDC (1.37: the store's value array)
};

// Dromed.exe 0x007BA498, 0x007BA49C
static cPosProp *gPosProp;
static cPosStore *gPosStore;

// Dromed.exe 0x004276E0 (with 0x00427720)
void ObjPosInit(void)
{
    gPosStore = new cPosStore;
    gPosProp = new cPosProp(gPosStore);
}

// Dromed.exe 0x00427AA0 (with 0x00427AC0)
void ObjPosTerm(void)
{
    SafeRelease(gPosStore);
    SafeRelease(gPosProp);
}

// Dromed.exe 0x00427120
Position *ObjPosGet(ObjID obj)
{
    Position *pos = NULL;

    if (gPosProp == NULL)
        return NULL;
    if (obj < OBJ_NULL) {
        gPosProp->Get(obj, &pos);
        return pos;
    }
    return gPosStore->Value(obj);
}

// Dromed.exe 0x00427180
mxs_vector *ObjPosGetLocVector(ObjID obj)
{
    Position *pos = ObjPosGet(obj);

    return pos != NULL ? &pos->loc.vec : NULL;
}

// Dromed.exe 0x00427520
Position *ObjPosGetUnsafe(ObjID obj)
{
    return gPosStore->Value(obj);
}

// The new position's location: the old cell is the hint now.
static void MoveTo(Position *pos, const mxs_vector *vec, const mxs_angvec *fac)
{
    pos->loc.vec = *vec;
    if (pos->loc.cell != CELL_INVALID)
        pos->loc.hint = pos->loc.cell;
    pos->loc.cell = CELL_INVALID;
    pos->fac = *fac;
}

// Dromed.exe 0x004271E0: in place, then touched (the listeners hear a
// modify).
void ObjPosUpdate(ObjID obj, const mxs_vector *vec, const mxs_angvec *fac)
{
    Position *pos = NULL;

    gPosProp->Create(obj);
    gPosProp->Get(obj, &pos);
    if (pos == NULL)
        return;
    MoveTo(pos, vec, fac);
    gPosProp->Touch(obj);
}

// Dromed.exe 0x00427420: the stored value, then set as a whole.
void ObjPosUpdateUnsafe(ObjID obj, const mxs_vector *vec, const mxs_angvec *fac)
{
    Position *pos = gPosStore->Value(obj);

    if (pos == NULL)
        return;
    MoveTo(pos, vec, fac);
    gPosProp->Set(obj, pos);
}

// Dromed.exe 0x00427500
void ObjPosCopyUpdate(ObjID obj, const Position *pos)
{
    gPosProp->Set(obj, (Position *)pos);
}

// ObjRotate, ObjTranslate, ObjPosSetLocation: the object's value (or the
// default) with one part changed, set as a whole.
static Position *PosToChange(ObjID obj, Position *local)
{
    Position *pos = local;

    *local = kDefaultPos;
    gPosProp->Get(obj, &pos);
    return pos;
}

// Dromed.exe 0x00427290
void ObjRotate(ObjID obj, const mxs_angvec *fac)
{
    Position local, *pos = PosToChange(obj, &local);

    pos->fac = *fac;
    gPosProp->Set(obj, pos);
}

// Dromed.exe 0x00427300
void ObjTranslate(ObjID obj, const mxs_vector *vec)
{
    Position local, *pos = PosToChange(obj, &local);

    pos->loc.vec = *vec;
    pos->loc.cell = CELL_INVALID;
    gPosProp->Set(obj, pos);
}

// Dromed.exe 0x00427390
void ObjPosSetLocation(ObjID obj, const Location *loc)
{
    Position local, *pos = PosToChange(obj, &local);

    pos->loc = *loc;
    gPosProp->Set(obj, pos);
}

// Dromed.exe 0x00427570: the references now (none in the port).
void ObjForceReref(ObjID obj)
{
    if (obj > OBJ_NULL && gPosStore->Value(obj) != NULL)
        gPosProp->ClearReref(obj);
}

// Dromed.exe 0x004275F0
void ObjPosTouch(ObjID obj)
{
    if (obj > OBJ_NULL && gPosStore->Value(obj) != NULL)
        gPosProp->AddChanged(obj);
}

// Dromed.exe 0x00427640
void ObjPosListen(ObjPosCB func, void *data)
{
    gPosProp->AddListener(func, data);
}

// Dromed.exe 0x004276D0
void ObjPosSynchronize(void)
{
    gPosProp->SendChangeCalls();
}

// Dromed.exe 0x00427B00: ObjDelRefs for every object (no references).
void ObjDeleteAllRefs(void)
{
}

// Dromed.exe 0x00427B30: each concrete object's cell found again (the
// hint kept), and its references rebuilt (none in the port).
void ObjBuildAllRefs(void)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    IObjectQuery *query = objSys->Iter(kObjectConcrete);
    Position *pos;
    ObjID obj;

    for (; !query->Done(); query->Next()) {
        obj = query->Object();
        if ((pos = gPosStore->Value(obj)) == NULL)
            continue;
        if (pos->loc.cell != CELL_INVALID)
            pos->loc.hint = pos->loc.cell;
        pos->loc.cell = CELL_INVALID;
        pos->loc.cell = pos->loc.hint = (short)ComputeCellForLocation(&pos->loc);
        gPosProp->ClearReref(obj);
    }
    query->Release();
    objSys->Release();
}
