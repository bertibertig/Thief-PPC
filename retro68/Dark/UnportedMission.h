// Thief PPC: stand-in for loading a mission (UnportedMission.cpp).
#ifndef UNPORTEDMISSION_H
#define UNPORTEDMISSION_H

class cZipStorage;

// miss<n>.mis: the world rep, its textures (fam.crf), the objects with
// their models (dark.gam, obj.crf) and the player start; TRUE when loaded.
int StandInLoadMission(int mission, cZipStorage *fam, cZipStorage *obj, cZipStorage *mesh, cZipStorage *motions);

#endif
