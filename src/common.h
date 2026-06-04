// common.h - shared types and constants across all modules
#ifndef POOL_COMMON_H
#define POOL_COMMON_H

#include "raylib.h"
#include "raymath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <math.h>
#include <time.h>

// Compatibility shim: DrawRectangleRoundedLines has different signatures across
// raylib versions (4-arg vs 5-arg with lineThick). To stay portable we draw a
// regular rectangle outline instead — visual difference is minimal.
static inline void DrawRRLines(Rectangle rect, float roundness, int segments, Color color) {
    (void)roundness; (void)segments;
    DrawRectangleLinesEx(rect, 1.5f, color);
}

// --- Window ---
#define DEFAULT_W 1280
#define DEFAULT_H 720
#define FPS_TARGET 60

// --- Table geometry ---
#define TABLE_HALF_LEN  14.0f
#define TABLE_HALF_WID   7.0f
#define TABLE_TOP        0.80f
#define RAIL_W           0.7f
#define RAIL_H           0.45f
#define BALL_R           0.30f
#define POCKET_R         0.55f
// Head string: cue ball must stay LEFT of this X during the break shot
// (real billiards calls this region 'the kitchen').
#define KITCHEN_X_MAX    (-TABLE_HALF_LEN * 0.5f)

// --- Physics tuning ---
#define FRICTION         0.987f
#define CUSHION_DAMP     0.88f
#define MIN_VEL          0.008f
#define MAX_POWER        2.6f
#define POWER_CHARGE_SPD 1.7f

// --- Counts ---
#define NUM_BALLS_8       16
#define NUM_BALLS_9       10  // cue + 1-9
#define NUM_BALLS_MAX     16
#define NUM_POCKETS        6
#define COMMENTARY_LINES   3

// --- Tournament ---
#define BRACKET_SLOTS      8

// --- Game modes ---
typedef enum {
    MODE_8BALL,
    MODE_9BALL,
    MODE_PRACTICE
} GameMode;

// --- Ball type ---
typedef enum {
    TYPE_NONE   = 0,
    TYPE_SOLID  = 1,
    TYPE_STRIPE = 2,
    TYPE_EIGHT  = 3,
    TYPE_CUE    = 4,
    TYPE_NUMBER = 5  // 9-ball mode: balls have no type
} BallType;

// --- Top-level screens ---
typedef enum {
    SCREEN_MENU,
    SCREEN_MODE_SELECT,
    SCREEN_OPTIONS,
    SCREEN_TOURNAMENT_SETUP,
    SCREEN_TOURNAMENT_BRACKET,
    SCREEN_PLAY,
    SCREEN_OVER
} Screen;

// --- Match phases ---
typedef enum {
    PHASE_BREAK,
    PHASE_OPEN,
    PHASE_PLAY,
    PHASE_DONE
} GamePhase;

// --- Per-shot phase ---
typedef enum {
    SHOT_AIM,
    SHOT_BIH,
    SHOT_FIRE,
    SHOT_RESOLVE
} ShotPhase;

// --- AI difficulty ---
typedef enum {
    AI_NONE,
    AI_EASY,
    AI_MEDIUM,
    AI_HARD
} AIDifficulty;

// --- Ball ---
typedef struct {
    Vector3  pos;
    Vector3  vel;
    int      number;
    BallType type;
    bool     pocketed;
    int      pocketedBy;     // -1 = not pocketed; 0 or 1 = the player who sank it
    Color    color;
    float    spinVisual;
} Ball;

// --- Player ---
typedef struct {
    char         name[24];
    BallType     type;        // 8-ball: SOLID/STRIPE/NONE
    int          ballsRemaining;
    int          fouls;
    bool         isAI;
    AIDifficulty difficulty;
    int          wins;        // tournament-wide
} Player;

// --- Pocketed ball record (for the side-tray UI) ---
typedef struct {
    int   number;
    Color color;
    bool  occupied;
} PocketedSlot;

// --- Match (everything resettable per game) ---
typedef struct {
    GameMode  mode;
    Ball      balls[NUM_BALLS_MAX];
    int       ballCount;
    Vector3   pockets[NUM_POCKETS];
    Player    players[2];
    int       currentPlayer;
    GamePhase phase;
    ShotPhase shot;
    float     aimAngle;
    float     power;
    bool      charging;
    int       pocketedThisShot[NUM_BALLS_MAX];
    int       pocketCountThisShot;
    bool      cuePocketedThisShot;
    bool      eightPocketedThisShot;
    bool      lowestSunkThisShot;   // 9-ball
    int       targetBallNumber;     // 9-ball: lowest on the table
    bool      firstHitWasLegal;     // simplified foul tracking
    int       firstBallHit;         // -1 if cue hit nothing yet this shot
    int       winnerIndex;
    float     aiThinkTimer;
    float     aiActionTimer;
    int       aiPhase;              // 0=think, 1=aim, 2=charge, 3=release
    float     aiTargetAim;
    float     aiTargetPower;
} Match;

// --- Tournament bracket node ---
typedef struct {
    char  p1Name[24];
    char  p2Name[24];
    bool  p1IsAI;
    bool  p2IsAI;
    AIDifficulty p1Diff;
    AIDifficulty p2Diff;
    int   winnerIdx;  // 0, 1, or -1 unplayed
    int   p1Score;
    int   p2Score;
    bool  needsHumanPlay;
} BracketMatch;

typedef struct {
    BracketMatch matches[7];   // 4 quarters + 2 semis + 1 final = 7
    int          round;        // 0=quarters, 1=semis, 2=final, 3=done
    int          champion;     // global slot index 0-7 of champion
} Tournament;

// --- Commentary ---
typedef struct {
    char  text[96];
    float ttl;        // seconds remaining before this line fades out
    float born;       // seconds since this line first appeared
} CommentaryLine;

#endif // POOL_COMMON_H