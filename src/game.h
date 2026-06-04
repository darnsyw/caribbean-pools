#ifndef POOL_GAME_H
#define POOL_GAME_H

#include "common.h"

void Game_InitPockets(Match* m);
void Game_NewMatch(Match* m, GameMode mode,
                   const char* p1Name, bool p1AI, AIDifficulty p1Diff,
                   const char* p2Name, bool p2AI, AIDifficulty p2Diff);
int  Game_CountRemainingByType(const Match* m, BallType t);
void Game_FireCueBall(Match* m, float angle, float power);
void Game_EndOfShot(Match* m);

#endif
