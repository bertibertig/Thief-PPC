// Thief PPC: src\object\traitprp.h: the trait manager's properties:
// DonorType (archetype or metaproperty; only donors have it) and SymName
// (the unique names of archetypes and metaproperties).
#ifndef TRAITPRP_H
#define TRAITPRP_H

#define PROP_DONOR_TYPE_NAME "DonorType"
#define PROP_SYMNAME_NAME "SymName"

void TraitPropertiesInit();
void TraitPropertiesTerm();

#endif
