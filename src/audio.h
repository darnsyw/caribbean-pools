#ifndef POOL_AUDIO_H
#define POOL_AUDIO_H

#include "common.h"

typedef struct {
    Sound brk, hit, cushion, pocket, foul, win, cheer, boo;
    bool  audioReady;
} GameSounds;

void Audio_Init(void);
void Audio_Shutdown(void);
void Audio_PlayBreak(void);
void Audio_PlayHit(float intensity);
void Audio_PlayCushion(float intensity);
void Audio_PlayPocket(void);
void Audio_PlayFoul(void);
void Audio_PlayWin(void);
void Audio_PlayCheer(void);
void Audio_PlayBoo(void);

void Commentary_Init(void);
void Commentary_Update(float dt);
void Commentary_Push(const char* fmt, ...);
void Commentary_Draw(int screenW, int screenH);
const char* Commentary_RandomBreak(void);
const char* Commentary_RandomGoodPocket(void);
const char* Commentary_RandomBadPocket(void);
const char* Commentary_RandomMiss(void);

#endif
