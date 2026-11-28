// Thief PPC: ..\src\gen.scr: gen.osm's script classes (139 in 1.37; the
// same 139 open miss01.osm). Reconstructed so far: JAccuse. The others
// wait on their engine systems (docs/todo.md, step 3.4).
#ifndef GEN_H
#define GEN_H

#include "drkscrpt.h"

// The classes in gen.osm's order, as the modules register them
// (RootScript first).
extern const sScrClassInstall g_aGenClasses[];
extern const uint g_nGenClasses;

// JAccuse (base RootScript; constructor miss01.osm 0x10017C90, factory
// MakeJAccuse 0x10043C82): slain by the player, or by something the
// player is culpable for, or itself a thing the player is culpable for,
// it posts "J'Accuse" to the player.
class cScr_JAccuse : public cScr_RootScript {
public:
    cScr_JAccuse(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "JAccuse"; }

protected:
    virtual void OnSlain_(sSlayMsg &msg, cMultiParm *pReply);
};

#endif
