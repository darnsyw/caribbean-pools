#ifndef POOL_TOURNAMENT_H
#define POOL_TOURNAMENT_H

#include "common.h"

void Tournament_Init(Tournament* t, const char* humanName, AIDifficulty diff);
void Tournament_AdvanceWinner(Tournament* t, int matchIdx, int winnerIdx);
int  Tournament_NextHumanMatch(const Tournament* t); // -1 if none in this round
void Tournament_AutoResolveAIMatches(Tournament* t);
bool Tournament_IsComplete(const Tournament* t);
const char* Tournament_RoundName(int round);

#endif
