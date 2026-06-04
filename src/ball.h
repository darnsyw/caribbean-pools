#ifndef POOL_BALL_H
#define POOL_BALL_H

#include "common.h"

Color    Ball_ColorFor(int n);
BallType Ball_TypeFor(int n, GameMode mode);
void     Ball_RackForMode(Match* m, GameMode mode);
void     Ball_PlaceCueAtHeadSpot(Match* m);
bool     Ball_AllStopped(const Match* m);
void     Ball_StepPhysics(Match* m);
int      Ball_LowestOnTable(const Match* m);

#endif
