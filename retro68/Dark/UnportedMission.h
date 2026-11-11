// Thief PPC: stand-in for loading a mission (UnportedMission.cpp).
#ifndef UNPORTEDMISSION_H
#define UNPORTEDMISSION_H

class cZipStorage;

// miss<n>.mis at difficulty 0..2: the world rep, its textures (fam.crf),
// the database (dbLoad: dark.gam and the mission), the objects with their
// models (obj.crf) and the player start; TRUE when loaded.
int StandInLoadMission(int mission, int difficulty, cZipStorage *fam, cZipStorage *obj, cZipStorage *mesh,
                       cZipStorage *motions);

#endif
