// Thief PPC: src\dark\drkdiff.h: preparing a mission for the difficulty
// (quest variable "Difficulty", 0 normal, 1 hard, 2 expert in Thief).
#ifndef DRKDIFF_H
#define DRKDIFF_H

void DarkDifficultyInit(void);
void DarkDifficultyTerm(void);
// After the mission's load: destroys, locks, closes and switches the
// objects whose difficulty properties say so, tells the scripts, and
// drops the goals the difficulty has no use for.
void DarkPrepLevelForDifficulty(void);

#endif
