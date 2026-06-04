#ifndef POOL_RENDER_H
#define POOL_RENDER_H

#include "common.h"

void Render_Init(void);
void Render_UpdateCamera(Camera3D* camera, const Match* m);
void Render_DrawRoom(void);
void Render_DrawTable(const Match* m);
void Render_DrawBalls(const Match* m);
void Render_DrawCueStick(const Match* m);

#endif
