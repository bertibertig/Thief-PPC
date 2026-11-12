// Thief PPC: src\dark\drkgame.h: Dark's game: its init, its part of the
// game mode's start and end, and its sim and render frames (drkgame.cpp).
#ifndef DRKGAME_H
#define DRKGAME_H

void dark_init_game(void);
void dark_term_game(void);
void dark_start_gamemode(int resume);
void dark_end_gamemode(int suspend);
void dark_sim_update_frame(void);
void dark_rend_update_frame(void);

#endif
