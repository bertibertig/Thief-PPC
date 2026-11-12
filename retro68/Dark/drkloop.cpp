// Thief PPC: src\dark\drkloop.c (Dromed.exe module drkloop.obj, data
// only): the modes that put Dark's simulation and rendering clients into
// the game mode and the base mode. The base one also names engfeat's
// mode (the engine features' clients, not reconstructed yet).

#include "drkloop.h"

#include "loopids.h"

DEFINE_LG_GUID(LOOPID_DarkGameClients, 0x331);
DEFINE_LG_GUID(LOOPID_DarkBaseClients, 0x332);

// 0x0077F118
static tLoopClientID *s_DarkGameClients[] = { &LOOPID_DarkSim, &LOOPID_DarkRender };
// 0x0077F150
static tLoopClientID *s_DarkBaseClients[] = { &LOOPID_DarkSim, &LOOPID_EngineFeatClients };

// 0x0077F120
sLoopModeDesc DarkGameClientsMode = {
    { &LOOPID_DarkGameClients, "Dark Game mode clients" },
    s_DarkGameClients,
    2
};

// 0x0077F158
sLoopModeDesc DarkBaseClientsMode = {
    { &LOOPID_DarkBaseClients, "Dark Base mode clients" },
    s_DarkBaseClients,
    2
};
