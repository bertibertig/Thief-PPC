// Thief PPC: stand-ins for the panel modes the mission loop pushes
// (UnportedPanels.cpp) until the front end is reconstructed (Phase 6):
// the main menu with the New Game screen (drkmenu.cpp), the loading
// screen and the debriefing (drkdebrf.cpp), the loadout (drkldout.cpp),
// the metagame (metagame.cpp), the book mode (drkbook.cpp) and the movie
// panel (panltool.cpp); and for the string resources the mission loop
// reads (strings.crf).
#ifndef UNPORTED_PANELS_H
#define UNPORTED_PANELS_H

class cStringResource;
class cZipStorage;

// The panels: pushed over the current mode (push TRUE) or in its place.
// Each comes back to the mission loop as the original's panel does.
void SwitchToMainMenuMode(int push);
void SwitchToMetaGameMode(int push);
void SwitchToLoadingMode(int push);
void SwitchToLoadoutMode(int push);
void SwitchToDebriefMode(int push);
void SwitchToDarkBookMode(int push, const char *name, const char *background);
// panltool.cpp: pushes a mode that plays the movie (movie_path); FALSE
// when there is none (or no_movies).
int MoviePanel(const char *name);

// The New Game screen's start (cNewGame::OnButtonList): a new campaign,
// the difficulty, the mission, the mission loop on to the mission; with
// unwind the modes above the mission loop end. Port: ppc_mission starts
// this way before the loop runs.
void UnportedNewGame(int mission, int difficulty, int unwind);

// A .crf archive through resname_base, NULL when it cannot be opened.
cZipStorage *StandInOpenArchive(const char *name);
// The string resource system (strings.crf "<table>.str"): the quoted
// value of "<key>:"; FALSE when there is none.
int StandInStringFetch(const char *table, const char *key, char *value, int size);
// The resource manager's Bind(table, "String", relpath) for the game
// strings (gamestr.cpp): "<relpath>.crf" through resname_base, the
// language's substorage first ("language" in the config), then the
// archive's root; the table's .STR parsed once and kept. NULL when there
// is none (also kept).
cStringResource *StandInBindStringRes(const char *table, const char *relpath);

#endif
