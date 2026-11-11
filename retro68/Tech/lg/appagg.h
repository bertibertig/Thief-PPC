// Thief PPC: x:\prj\tech\h\appagg.h and lg\appagg.cpp: the application
// aggregate, through which the engine's subsystems find each other
// (AppGetObj(IObjectSystem) and the like).
#ifndef APPAGG_H
#define APPAGG_H

#include "comtools.h"

// The interface id of the application aggregate, AddRef'd, or NULL.
void *AppGetAggregated(REFIID id);
// Set once at startup (appcore).
void AppSetAggregate(IUnknown *aggregate);

#define AppGetObj(INTERFACE) ((INTERFACE *)AppGetAggregated(&IID_##INTERFACE))

#endif
