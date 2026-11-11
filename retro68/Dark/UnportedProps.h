// Thief PPC: stand-in registration of the properties and relations the
// game files hold whose modules are not reconstructed yet
// (UnportedProps.cpp). Each is made as its module makes it in Dromed.exe
// 1.37 (description, store, block version): plain values through the
// typed creators, structures as blocks with the field layout known so
// far. A module reconstructed later makes its own and leaves this table.
#ifndef UNPORTEDPROPS_H
#define UNPORTEDPROPS_H

#include "propface.h"

DECLARE_LG_GUID(IID_IUnportedBlockProperty);

// A structure property seen as its block (the store's copy; the donor's
// when obj has none).
DECLARE_TYPED_PROPERTY(IUnportedBlockProperty, void *);

// After the property and link managers exist: makes every property and
// relation of the table that is not there yet.
void UnportedPropsInit(void);
void UnportedPropsTerm(void);

// The table's sizes (for the host test).
int UnportedPropCount(void);
int UnportedRelationCount(void);

#endif
