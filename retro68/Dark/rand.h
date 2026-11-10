// Thief PPC: rand.cpp: the game's random numbers (R250).
#ifndef RAND_H
#define RAND_H

long Rand250(void);
void Rand250Seed(int seed);
void RandInit(void);
// 0..0x7FFF.
int Rand(void);
// low..high, low when high <= low.
int RandRange(int low, int high);

#endif
