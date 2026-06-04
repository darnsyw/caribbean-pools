#ifndef POOL_AI_H
#define POOL_AI_H

#include "common.h"

// Called once when it becomes the AI's turn — picks aim+power
void AI_PlanShot(Match* m);

// Called every frame during AI shot — animates aim, charges, releases
// returns true when the AI has fired
bool AI_Update(Match* m, float dt);

#endif
