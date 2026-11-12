// Thief PPC: stand-in for loading a mission (UnportedMission.cpp).
#ifndef UNPORTEDMISSION_H
#define UNPORTEDMISSION_H

// The loading screen's work: miss<n>.mis's world rep, its textures
// (fam.crf) and the database (dark.gam and the mission); TRUE when
// loaded.
int StandInLoadMission(int mission);
// The mission loop's player creation: the renderer's objects and the
// creatures from the object system, their models (obj.crf, mesh.crf) and
// the camera at the player start (or ppc_location).
void StandInPlayerCreate(void);

#endif
