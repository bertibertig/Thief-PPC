// Thief PPC: x:\prj\tech\h\appcore.h, the application core (part): the
// application aggregate's creation and shutdown. _AppMain and the startup
// flags follow with the real startup chain.
#ifndef APPCORE_H
#define APPCORE_H

#include "aggmemb.h"

// Create the application aggregate and make it the one AppGetObj asks.
HRESULT AppAggregateCreate(REFIID id);
// End and release the aggregate (atexit in the original).
void AppOnExit(void);

#endif
