// main.c — entry point and top-level screen state machine
#include "common.h"
#include "audio.h"
#include "ball.h"
#include "game.h"
#include "ai.h"
#include "tournament.h"
#include "ui.h"
#include "render.h"

// ============== Globals ==============
static int        g_screenW = DEFAULT_W;
static int        g_screenH = DEFAULT_H;
static bool       g_fullscreen = false;
static bool       g_cursorVisible = true;
static Screen     g_screen = SCREEN_MENU;
static Match      g_match;
static Tournament g_tournament;
static Camera3D   g_camera = {0};
static float      g_fadeAlpha = 0.0f;
static int        g_pendingScreen = -1;
static GameMode   g_lastMode = MODE_8BALL;
static AIDifficulty g_lastDifficulty = AI_MEDIUM;
static bool       g_inTournament = false;
static int        g_tournamentMatchIdx = -1;

// Options state
static AIDifficulty g_optDifficulty = AI_MEDIUM;
static GameMode     g_optMode       = MODE_8BALL;

// User-editable player names (typed on the main menu).
// Defaults are used until the user types anything.
static char g_humanName[24] = "Player 1";
static char g_p2Name[24]    = "PLAYER 2";

// Which name field is being edited on the main menu (0 = none, 1 = you, 2 = p2)
static int  g_nameFocus = 1;

// Append printable chars from the keyboard buffer into the focused name field;
// BACKSPACE deletes; ENTER moves focus or closes editing.
static void HandleNameInput(void) {
    char* tgt = NULL;
    if (g_nameFocus == 1) tgt = g_humanName;
    else if (g_nameFocus == 2) tgt = g_p2Name;
    if (!tgt) return;

    int key = GetCharPressed();
    while (key > 0) {
        if (key >= 32 && key <= 125) {
            int len = (int)strlen(tgt);
            if (len < 22) {           // hard limit: 22 characters
                tgt[len] = (char)key;
                tgt[len + 1] = 0;
            }
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) {
        int len = (int)strlen(tgt);
        if (len > 0) tgt[len - 1] = 0;
    }
    // Pressing ENTER confirms the field and hides the cursor.
    // If the field was left empty, restore the default so the player still
    // has a readable name on the scoreboard.
    if (IsKeyPressed(KEY_ENTER)) {
        if (g_nameFocus == 1 && g_humanName[0] == 0) {
            strncpy(g_humanName, "Player 1", sizeof(g_humanName) - 1);
            g_humanName[sizeof(g_humanName) - 1] = 0;
        }
        if (g_nameFocus == 2 && g_p2Name[0] == 0) {
            strncpy(g_p2Name, "Player 2", sizeof(g_p2Name) - 1);
            g_p2Name[sizeof(g_p2Name) - 1] = 0;
        }
        g_nameFocus = 0;   // unfocus -> cursor disappears
    }
}

// Draw a labelled text input box. Returns true if clicked (caller can take focus).
static bool DrawNameInput(int x, int y, int w, int h, const char* label,
                          const char* value, bool focused) {
    Color bg = focused ? (Color){50, 90, 150, 255} : (Color){30, 50, 90, 200};
    Color edge = focused ? (Color){180, 220, 255, 255} : UI_PANEL_BORDER;
    DrawRectangleRounded((Rectangle){x, y, w, h}, 0.25f, 8, bg);
    DrawRRLines((Rectangle){x, y, w, h}, 0.25f, 8, edge);

    DrawTextEx(UI_GetFont(), label, (Vector2){(float)(x + 14), (float)(y + 8)},
               (float)(18), 1.0f, UI_TEXT_DIM);
    DrawTextEx(UI_GetFont(), value, (Vector2){(float)(x + 14), (float)(y + 30)},
               (float)(28), 1.0f, UI_TEXT);

    // Blinking cursor at end of text when focused
    if (focused && ((int)(GetTime() * 2) & 1)) {
        int tw = (int)MeasureTextEx(UI_GetFont(), value, (float)(28), 1.0f).x;
        DrawRectangle(x + 14 + tw + 2, y + 32, 3, 24, UI_TEXT);
    }

    Rectangle r = {(float)x, (float)y, (float)w, (float)h};
    bool clicked = CheckCollisionPointRec(GetMousePosition(), r) &&
                   IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    return clicked;
}

// =============================================================
//  Helpers
// =============================================================
static void HandleResize(void) {
    g_screenW = GetScreenWidth();
    g_screenH = GetScreenHeight();
}

static void PoolToggleFullscreen(void) {
    // Always release the cursor before toggling — fullscreen flips can lose it
    g_cursorVisible = true;
    ShowCursor();
    EnableCursor();
    if (g_fullscreen) {
        ToggleFullscreen();
        g_fullscreen = false;
    } else {
        int monitor = GetCurrentMonitor();
        SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
        ToggleFullscreen();
        g_fullscreen = true;
    }
    HandleResize();
}

static void FadeTo(int newScreen) {
    g_pendingScreen = newScreen;
    g_fadeAlpha = 0.0f;
}

static void UpdateFade(float dt) {
    if (g_pendingScreen >= 0) {
        g_fadeAlpha += dt * 3.0f;
        if (g_fadeAlpha >= 1.0f) {
            g_screen = (Screen)g_pendingScreen;
            g_pendingScreen = -1;
        }
    } else if (g_fadeAlpha > 0) {
        g_fadeAlpha -= dt * 3.0f;
        if (g_fadeAlpha < 0) g_fadeAlpha = 0;
    }
}

// =============================================================
//  Match input handling (human shots)
// =============================================================
static void HandleHumanAimInput(float dt) {
    if (g_match.phase == PHASE_DONE) return;
    // Keyboard aim — primary
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  g_match.aimAngle += 1.6f * dt;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) g_match.aimAngle -= 1.6f * dt;
    // Mouse aim — hold right mouse button to enable. Keeps the cursor usable
    // for menus and prevents accidental aim when the user moves the mouse off-window.
    if (IsMouseButtonDown(MOUSE_RIGHT_BUTTON)) {
        Vector2 md = GetMouseDelta();
        g_match.aimAngle += md.x * -0.004f;
    }

    if (IsKeyDown(KEY_SPACE)) {
        g_match.charging = true;
        g_match.power += POWER_CHARGE_SPD * dt;
        if (g_match.power > MAX_POWER) g_match.power = MAX_POWER;
    } else if (g_match.charging) {
        Game_FireCueBall(&g_match, g_match.aimAngle, g_match.power);
        g_match.power = 0;
        g_match.charging = false;
    }
}

static void HandleBallInHandInput(float dt) {
    float spd = 6.0f * dt;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    g_match.balls[0].pos.z -= spd;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  g_match.balls[0].pos.z += spd;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  g_match.balls[0].pos.x -= spd;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) g_match.balls[0].pos.x += spd;
    g_match.balls[0].pos.x = Clamp(g_match.balls[0].pos.x,
                                   -TABLE_HALF_LEN + BALL_R, TABLE_HALF_LEN - BALL_R);
    g_match.balls[0].pos.z = Clamp(g_match.balls[0].pos.z,
                                   -TABLE_HALF_WID + BALL_R, TABLE_HALF_WID - BALL_R);

    // On the BREAK shot the cue ball is restricted to the kitchen (left of
    // the head string), like a real opening break. After the break (any
    // other ball-in-hand from fouls/scratches), the cue can be placed
    // anywhere on the table.
    if (g_match.phase == PHASE_BREAK) {
        g_match.balls[0].pos.x = Clamp(g_match.balls[0].pos.x,
                                       -TABLE_HALF_LEN + BALL_R,
                                       KITCHEN_X_MAX - BALL_R);
    }

    // Prevent the cue ball from overlapping any other ball during placement.
    // Push the cue out along the collision normal so it sits flush against
    // neighboring balls instead of sliding underneath them. Iterate a few
    // times because resolving one overlap can create another.
    for (int iter = 0; iter < 4; iter++) {
        bool moved = false;
        for (int j = 1; j < g_match.ballCount; j++) {
            if (g_match.balls[j].pocketed) continue;
            float dx = g_match.balls[0].pos.x - g_match.balls[j].pos.x;
            float dz = g_match.balls[0].pos.z - g_match.balls[j].pos.z;
            float dist2 = dx*dx + dz*dz;
            float minD = BALL_R * 2.0f;
            if (dist2 < minD * minD) {
                float dist = sqrtf(dist2);
                if (dist < 0.0001f) {
                    g_match.balls[0].pos.x = g_match.balls[j].pos.x + minD;
                } else {
                    float nx = dx / dist, nz = dz / dist;
                    g_match.balls[0].pos.x = g_match.balls[j].pos.x + nx * minD;
                    g_match.balls[0].pos.z = g_match.balls[j].pos.z + nz * minD;
                }
                g_match.balls[0].pos.x = Clamp(g_match.balls[0].pos.x,
                                               -TABLE_HALF_LEN + BALL_R, TABLE_HALF_LEN - BALL_R);
                g_match.balls[0].pos.z = Clamp(g_match.balls[0].pos.z,
                                               -TABLE_HALF_WID + BALL_R, TABLE_HALF_WID - BALL_R);
                moved = true;
            }
        }
        if (!moved) break;
    }

    if (IsKeyPressed(KEY_ENTER)) g_match.shot = SHOT_AIM;
}

// =============================================================
//  Cursor management — never lock the cursor; just hide it visually.
//  Always return cursor on state changes and focus loss.
// =============================================================
static void EnsureCursorVisible(void) {
    if (!g_cursorVisible) {
        ShowCursor();
        EnableCursor();
        g_cursorVisible = true;
    }
}
static void HideCursorForAim(void) {
    if (g_cursorVisible) {
        HideCursor();
        g_cursorVisible = false;
    }
}

// =============================================================
//  Match update
// =============================================================
static void UpdateMatch(float dt) {
    // Hard panic: Ctrl+Q always returns to menu safely
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
        IsKeyPressed(KEY_Q)) {
        EnsureCursorVisible();
        FadeTo(SCREEN_MENU);
        return;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        EnsureCursorVisible();
        FadeTo(SCREEN_MENU);
        return;
    }
    // Pause game logic when window loses focus, and release the cursor
    if (!IsWindowFocused()) {
        EnsureCursorVisible();
        return;
    }
    Player* curr = &g_match.players[g_match.currentPlayer];

    // Detect player transition to AI and freshly plan the shot.
    static int s_lastPlayer = -1;
    static GamePhase s_lastPhase = PHASE_BREAK;
    if (g_match.currentPlayer != s_lastPlayer || g_match.phase != s_lastPhase) {
        if (curr->isAI && g_match.shot == SHOT_AIM &&
            g_match.phase != PHASE_DONE) {
            // Reset stale AI state and plan from scratch
            g_match.aiPhase = 0;
            g_match.aiThinkTimer = 0;
            g_match.aiActionTimer = 0;
            g_match.power = 0;
            g_match.charging = false;
            AI_PlanShot(&g_match);
        }
        s_lastPlayer = g_match.currentPlayer;
        s_lastPhase = g_match.phase;
    }

    switch (g_match.shot) {
        case SHOT_AIM:
            if (curr->isAI && g_match.phase != PHASE_DONE) {
                EnsureCursorVisible();
                // Plan once at the start of each AI turn (handled above).
                // If for some reason planning never happened, do it now.
                if (g_match.aiThinkTimer <= 0 && g_match.aiPhase == 0) {
                    AI_PlanShot(&g_match);
                }
                if (AI_Update(&g_match, dt)) {
                    Game_FireCueBall(&g_match, g_match.aimAngle, g_match.power);
                    g_match.power = 0;
                    g_match.charging = false;
                    g_match.aiPhase = 0;
                    g_match.aiThinkTimer = 0;
                }
            } else {
                EnsureCursorVisible();
                HandleHumanAimInput(dt);
            }
            break;
        case SHOT_BIH:
            if (curr->isAI) {
                // AI auto-places at head spot
                Ball_PlaceCueAtHeadSpot(&g_match);
                g_match.shot = SHOT_AIM;
                AI_PlanShot(&g_match);
            } else {
                EnsureCursorVisible();
                HandleBallInHandInput(dt);
            }
            break;
        case SHOT_FIRE:
            Ball_StepPhysics(&g_match);
            if (Ball_AllStopped(&g_match)) g_match.shot = SHOT_RESOLVE;
            break;
        case SHOT_RESOLVE:
            Game_EndOfShot(&g_match);
            // Set up AI for the next turn if needed
            if (g_match.phase != PHASE_DONE &&
                g_match.players[g_match.currentPlayer].isAI &&
                g_match.shot == SHOT_AIM) {
                AI_PlanShot(&g_match);
            }
            break;
    }

    if (g_match.phase == PHASE_DONE) {
        // Wait a moment, then go to over screen
        static float linger = 0;
        linger += dt;
        if (linger > 2.5f) {
            linger = 0;
            // Tournament: record the result
            if (g_inTournament && g_tournamentMatchIdx >= 0) {
                BracketMatch* bm = &g_tournament.matches[g_tournamentMatchIdx];
                bm->winnerIdx = g_match.winnerIndex;
                bm->p1Score = (g_match.winnerIndex == 0) ? 5 : GetRandomValue(0, 4);
                bm->p2Score = (g_match.winnerIndex == 1) ? 5 : GetRandomValue(0, 4);
                Tournament_AdvanceWinner(&g_tournament, g_tournamentMatchIdx, g_match.winnerIndex);
                Tournament_AutoResolveAIMatches(&g_tournament);
                g_tournamentMatchIdx = -1;
                FadeTo(SCREEN_TOURNAMENT_BRACKET);
            } else {
                FadeTo(SCREEN_OVER);
            }
        }
    }
}

// =============================================================
//  Match draw
// =============================================================
static void DrawMatchScreen(void) {
    Render_UpdateCamera(&g_camera, &g_match);
    BeginMode3D(g_camera);
        Render_DrawRoom();
        Render_DrawTable(&g_match);
        Render_DrawBalls(&g_match);
        Render_DrawCueStick(&g_match);
    EndMode3D();

    UI_DrawAimGuide2D(&g_match, g_camera);
    UI_DrawBallNumbers2D(&g_match, g_camera);

    UI_DrawScoreboard(g_screenW, &g_match);
    UI_DrawBallTray(g_screenW/2 - 480, 110, &g_match);
    UI_DrawPowerMeter(g_screenW - 100, 240, 56, 420, g_match.power, MAX_POWER);

    Commentary_Draw(g_screenW, g_screenH);

    const char* hint =
        (g_match.shot == SHOT_AIM)  ? "A/D: Aim   |   Hold RIGHT-CLICK + drag: Fine aim   |   Hold SPACE: Charge & Shoot   |   ESC: Menu" :
        (g_match.shot == SHOT_BIH)  ? "WASD/Arrows: Place cue   |   ENTER: Confirm" :
                                       "Balls in motion...";
    UI_DrawHelpHint(g_screenW, g_screenH, hint);

    if (g_match.players[g_match.currentPlayer].isAI && g_match.shot == SHOT_AIM) {
        const char* think = "Opponent is thinking...";
        int tw = (int)MeasureTextEx(UI_GetFont(), think, (float)(30), 1.0f).x;
        DrawTextEx(UI_GetFont(), think, (Vector2){(float)(g_screenW - tw - 120), (float)(220)}, (float)(30), 1.0f, UI_ACCENT);
    }
}

// =============================================================
//  Caribbean-style background scene for the main menu.
//  Drawn entirely with raylib primitives — no image assets needed.
// =============================================================
static void DrawPalmTree(int baseX, int baseY, int height, float windT) {
    Color trunkDark  = (Color){55, 32, 18, 255};
    Color trunkLight = (Color){95, 60, 30, 255};
    int segs = height / 6;
    int prevX = baseX, prevY = baseY;
    for (int i = 0; i <= segs; i++) {
        float t = (float)i / segs;
        int x = baseX + (int)(sinf(t * 1.4f) * 28);
        int y = baseY - (int)(t * height);
        Color c = (i & 1) ? trunkDark : trunkLight;
        DrawLineEx((Vector2){prevX, prevY}, (Vector2){x, y}, 9.0f, c);
        prevX = x; prevY = y;
    }
    int topX = prevX, topY = prevY;
    Color leafA = (Color){25, 95, 45, 255};
    Color leafB = (Color){40, 130, 60, 255};
    for (int i = 0; i < 9; i++) {
        float baseAngle = (PI * 2.0f / 9.0f) * i - PI * 0.5f;
        float sway = sinf(windT * 1.4f + i * 0.7f) * 0.10f;
        float a = baseAngle + sway;
        float len = 70 + (i % 2) * 18;
        int tipX = topX + (int)(cosf(a) * len);
        int tipY = topY + (int)(sinf(a) * len * 0.55f) - 12;
        Vector2 v0 = {topX, topY};
        Vector2 v1 = {tipX, tipY};
        Vector2 v2 = {topX + (int)(cosf(a + 0.25f) * 18), topY + (int)(sinf(a + 0.25f) * 10) - 4};
        Vector2 v3 = {topX + (int)(cosf(a - 0.25f) * 18), topY + (int)(sinf(a - 0.25f) * 10) - 4};
        DrawTriangle(v0, v2, v1, (i & 1) ? leafA : leafB);
        DrawTriangle(v0, v1, v3, (i & 1) ? leafB : leafA);
    }
    DrawCircle(topX - 3, topY + 4, 5, (Color){50, 30, 15, 255});
    DrawCircle(topX + 5, topY + 6, 4, (Color){50, 30, 15, 255});
}

// =============================================================
//  Caribbean flag bunting on the menu background.
//  Each draw function takes a top-left x, y and a width/height. Flags are
//  drawn from raylib rectangle/triangle/circle primitives - no image assets.
// =============================================================
static void DrawFlagJamaica(int x, int y, int w, int h) {
    // Yellow saltire (X) dividing green (top/bottom) and black (left/right)
    Color black = (Color){15, 15, 15, 255};
    Color green = (Color){0, 150, 60, 255};
    Color gold  = (Color){250, 200, 30, 255};
    // Fill background green first
    DrawRectangle(x, y, w, h, green);
    // Black left/right triangles
    DrawTriangle((Vector2){x, y}, (Vector2){x + w/2, y + h/2},
                 (Vector2){x, y + h}, black);
    DrawTriangle((Vector2){x + w, y}, (Vector2){x + w, y + h},
                 (Vector2){x + w/2, y + h/2}, black);
    // Gold saltire bands
    DrawLineEx((Vector2){x, y}, (Vector2){x + w, y + h}, 3.0f, gold);
    DrawLineEx((Vector2){x, y + h}, (Vector2){x + w, y}, 3.0f, gold);
}

static void DrawFlagBarbados(int x, int y, int w, int h) {
    // Blue / gold / blue vertical thirds with a black trident in the middle
    Color blue = (Color){0, 70, 145, 255};
    Color gold = (Color){250, 200, 30, 255};
    Color black = (Color){15, 15, 15, 255};
    int third = w / 3;
    DrawRectangle(x,           y, third, h, blue);
    DrawRectangle(x + third,   y, third, h, gold);
    DrawRectangle(x + third*2, y, third, h, blue);
    // Simplified broken trident: short black vertical with three prongs
    int cx = x + w/2;
    int cy = y + h/2;
    DrawRectangle(cx - 1, cy - h/3, 2, (int)(h*0.6f), black);   // shaft
    DrawRectangle(cx - h/8, cy - h/3, h/4, 2, black);            // crossbar
    DrawRectangle(cx - h/8, cy - h/3, 2, h/6, black);            // left prong
    DrawRectangle(cx + h/8 - 2, cy - h/3, 2, h/6, black);        // right prong
}

static void DrawFlagBahamas(int x, int y, int w, int h) {
    // Aqua / gold / aqua horizontal thirds with a black triangle hoist-side
    Color aqua = (Color){0, 165, 195, 255};
    Color gold = (Color){250, 200, 30, 255};
    Color black = (Color){15, 15, 15, 255};
    int third = h / 3;
    DrawRectangle(x, y,             w, third, aqua);
    DrawRectangle(x, y + third,     w, third, gold);
    DrawRectangle(x, y + third*2,   w, third, aqua);
    // Black triangle on the left (hoist side)
    DrawTriangle((Vector2){x, y}, (Vector2){x + w/3, y + h/2},
                 (Vector2){x, y + h}, black);
}

static void DrawFlagTrinidad(int x, int y, int w, int h) {
    // Red field with a diagonal black band bordered by white running from
    // top-left to bottom-right
    Color red   = (Color){220, 30, 35, 255};
    Color white = (Color){250, 250, 245, 255};
    Color black = (Color){15, 15, 15, 255};
    DrawRectangle(x, y, w, h, red);
    // White diagonal band first (wider), then black on top (narrower)
    DrawLineEx((Vector2){x, y}, (Vector2){x + w, y + h}, 7.0f, white);
    DrawLineEx((Vector2){x, y}, (Vector2){x + w, y + h}, 4.0f, black);
}

static void DrawFlagBunting(int w, int h) {
    // A gentle drooping rope across the upper portion of the screen with
    // little flags hanging from it. Looks like a Caribbean beach party.
    float t = (float)GetTime();
    int yRope0  = (int)(h * 0.06f);
    int yRopeMid= (int)(h * 0.13f);
    int xStart  = 60;
    int xEnd    = w - 60;
    int span    = xEnd - xStart;

    // Rope (two short arcs going down then up between three anchor points)
    int xMid = (xStart + xEnd) / 2;
    // Approximate the curve with short segments
    Color rope = (Color){40, 30, 18, 200};
    int segs = 40;
    for (int i = 0; i < segs; i++) {
        float t0 = (float)i / segs;
        float t1 = (float)(i + 1) / segs;
        // Parabola-ish sag: y goes down then back up
        float y0 = yRope0 + sinf(t0 * PI) * (yRopeMid - yRope0);
        float y1 = yRope0 + sinf(t1 * PI) * (yRopeMid - yRope0);
        int x0 = xStart + (int)(t0 * span);
        int x1 = xStart + (int)(t1 * span);
        DrawLineEx((Vector2){x0, y0}, (Vector2){x1, y1}, 2.0f, rope);
    }

    // Hang flags along the rope
    int flagCount = 9;
    int fw = 44, fh = 28;
    for (int i = 0; i < flagCount; i++) {
        float ti = (float)(i + 1) / (flagCount + 1);
        int fx = xStart + (int)(ti * span) - fw / 2;
        float ropeY = yRope0 + sinf(ti * PI) * (yRopeMid - yRope0);
        // Sway each flag slightly with time
        float sway = sinf(t * 1.8f + i * 0.9f) * 2.0f;
        int fy = (int)ropeY + 2;
        int fxs = fx + (int)sway;
        // Small attach line from rope to flag
        DrawLineEx((Vector2){fx + fw/2, ropeY},
                   (Vector2){fxs + fw/2, fy}, 1.5f, rope);
        switch (i % 4) {
            case 0: DrawFlagJamaica(fxs, fy, fw, fh); break;
            case 1: DrawFlagBarbados(fxs, fy, fw, fh); break;
            case 2: DrawFlagBahamas(fxs, fy, fw, fh); break;
            case 3: DrawFlagTrinidad(fxs, fy, fw, fh); break;
        }
        // Subtle flag border
        DrawRectangleLines(fxs, fy, fw, fh, (Color){0, 0, 0, 90});
    }
}

static void DrawCaribbeanBG(int w, int h) {
    float t = (float)GetTime();
    int horizonY = (int)(h * 0.58f);

    // Sky gradient — tropical dawn (deep blue → peach near horizon)
    DrawRectangleGradientV(0, 0, w, horizonY,
                           (Color){55, 130, 200, 255},
                           (Color){255, 195, 145, 255});

    // Sun with soft halo
    int sunX = (int)(w * 0.72f);
    int sunY = horizonY - 70;
    for (int r = 110; r > 42; r -= 6) {
        unsigned char a = (unsigned char)((110 - r) * 2);
        DrawCircle(sunX, sunY, r, (Color){255, 225, 160, a});
    }
    DrawCircle(sunX, sunY, 42, (Color){255, 245, 205, 255});

    // Wispy drifting clouds
    Color cloud = (Color){255, 255, 255, 190};
    int c1x = ((int)(w * 0.12f + t * 8.0f)) % (w + 200) - 100;
    DrawEllipse(c1x,        (int)(h * 0.16f), 55, 16, cloud);
    DrawEllipse(c1x + 35,   (int)(h * 0.14f), 42, 14, cloud);
    DrawEllipse(c1x + 70,   (int)(h * 0.16f), 40, 14, cloud);
    int c2x = ((int)(w * 0.55f + t * 12.0f)) % (w + 200) - 100;
    DrawEllipse(c2x,        (int)(h * 0.10f), 48, 14, cloud);
    DrawEllipse(c2x + 30,   (int)(h * 0.09f), 38, 12, cloud);

    // Distant island silhouettes on the horizon
    Color isleFar  = (Color){45, 95, 80, 255};
    Color isleNear = (Color){35, 75, 60, 255};
    DrawEllipse((int)(w * 0.22f), horizonY + 4, 110, 22, isleFar);
    DrawEllipse((int)(w * 0.30f), horizonY + 2, 70,  16, isleFar);
    DrawEllipse((int)(w * 0.85f), horizonY + 5, 95,  20, isleNear);

    // Ocean — turquoise to deep blue
    DrawRectangleGradientV(0, horizonY, w, h - horizonY,
                           (Color){70, 175, 185, 255},
                           (Color){12, 55, 105, 255});

    // Sun reflection shimmering on the water
    for (int i = 0; i < 14; i++) {
        float ty  = (float)i / 14.0f;
        int yPos  = horizonY + (int)((h - horizonY) * ty);
        int width = 60 + (int)(sinf(t * 2.0f + i * 0.6f) * 12);
        unsigned char a = (unsigned char)((1.0f - ty) * 130);
        DrawRectangle(sunX - width / 2, yPos, width, 4,
                      (Color){255, 235, 190, a});
    }

    // Wave streaks
    for (int i = 0; i < 18; i++) {
        float ty = (float)i / 18.0f;
        int yPos = horizonY + 8 + (int)((h - horizonY - 50) * ty);
        int xOff = (int)(sinf(t * 0.8f + i * 1.3f) * 40);
        int len  = 50 + (i % 4) * 30;
        int xStart = ((i * 191) % w) + xOff;
        unsigned char a = (unsigned char)(120 - (int)(ty * 80));
        DrawRectangle(xStart, yPos, len, 2, (Color){220, 240, 245, a});
    }

    // Sandy beach strip across the bottom
    DrawRectangleGradientV(0, h - 55, w, 55,
                           (Color){245, 220, 165, 230},
                           (Color){200, 165, 110, 255});

    // Caribbean flag bunting hanging across the upper portion of the menu
    DrawFlagBunting(w, h);

    // Foreground palm trees — left and right
    DrawPalmTree(95,      h - 35, 320, t);
    DrawPalmTree(w - 110, h - 30, 290, t + 1.7f);

    // Subtle dark vignette behind the title/buttons for readability
    DrawRectangleGradientH(0, 0, (int)(w * 0.25f), h,
                           (Color){0, 0, 0, 90}, (Color){0, 0, 0, 0});
    DrawRectangleGradientH((int)(w * 0.75f), 0, (int)(w * 0.25f), h,
                           (Color){0, 0, 0, 0}, (Color){0, 0, 0, 90});
    DrawRectangle((int)(w * 0.25f), (int)(h * 0.10f),
                  (int)(w * 0.50f), (int)(h * 0.78f),
                  (Color){0, 0, 0, 70});
}

// =============================================================
//  Menus
// =============================================================
static void DrawMainMenu(void) {
    DrawCaribbeanBG(g_screenW, g_screenH);

    const char* titleTxt = "CARIBBEAN POOLS PRO";
    int titleSize = 100;
    int titleW = (int)MeasureTextEx(UI_GetFont(), titleTxt, (float)(titleSize), 1.0f).x;
    UI_DrawTitle(titleTxt, g_screenW/2 - titleW/2, g_screenH/2 - 320, titleSize, UI_GOLD);
    UI_DrawTextCentered("3D POOL - TOURNAMENT EDITION", 0, g_screenH/2 - 215,
                        g_screenW, 32, UI_TEXT);

    // --- Name inputs (Your Name + Player 2 Name) ---
    int nbw = 380, nbh = 70, ngap = 20;
    int nbx = g_screenW/2 - nbw - ngap/2;
    int nby = g_screenH/2 - 170;
    if (DrawNameInput(nbx,          nby, nbw, nbh, "YOUR NAME",
                      g_humanName, g_nameFocus == 1)) g_nameFocus = 1;
    if (DrawNameInput(nbx+nbw+ngap, nby, nbw, nbh, "PLAYER 2 NAME (FOR MULTIPLAYER)",
                      g_p2Name,    g_nameFocus == 2)) g_nameFocus = 2;
    HandleNameInput();

    int bw = 400, bh = 76, gap = 18;     // big readable menu buttons
    int bx = g_screenW/2 - bw/2;
    int by = g_screenH/2 - 70;

    if (UI_Button((UIButton){{bx, by + 0*(bh+gap), bw, bh}, "QUICK MATCH",  true,  false})) {
        // Solo: you vs the AI at the current selected difficulty.
        const char* p1 = (g_humanName[0] != 0) ? g_humanName : "Player 1";
        Game_NewMatch(&g_match, g_optMode,
                      p1, false, AI_NONE,
                      "CPU", true, g_optDifficulty);
        g_inTournament = false;
        FadeTo(SCREEN_PLAY);
    }
    if (UI_Button((UIButton){{bx, by + 1*(bh+gap), bw, bh}, "MULTIPLAYER", false, false})) {
        // Hot-seat 2-player game using both typed names (or defaults if empty).
        const char* p1 = (g_humanName[0] != 0) ? g_humanName : "Player 1";
        const char* p2 = (g_p2Name[0]    != 0) ? g_p2Name    : "Player 2";
        Game_NewMatch(&g_match, g_optMode,
                      p1, false, AI_NONE,
                      p2, false, AI_NONE);
        g_inTournament = false;
        FadeTo(SCREEN_PLAY);
    }
    if (UI_Button((UIButton){{bx, by + 2*(bh+gap), bw, bh}, "TOURNAMENT",  false, false})) {
        // Tournament uses the typed user name as seed-1.
        FadeTo(SCREEN_TOURNAMENT_SETUP);
    }
    if (UI_Button((UIButton){{bx, by + 3*(bh+gap), bw, bh}, "GAME MODE",  false, false})) {
        FadeTo(SCREEN_MODE_SELECT);
    }
    if (UI_Button((UIButton){{bx, by + 4*(bh+gap), bw, bh}, "OPTIONS",    false, false})) {
        FadeTo(SCREEN_OPTIONS);
    }
    if (UI_Button((UIButton){{bx, by + 5*(bh+gap), bw, bh}, "QUIT",       false, true})) {
        CloseWindow();
    }
    // Footer hint removed - F11 toggle is gone and the sound-file note isn't needed on the main menu.
}

static void DrawModeSelect(void) {
    UI_DrawGradientBG(g_screenW, g_screenH);

    // Title centered with measured width so it sits dead-centre at any size.
    const char* titleTxt = "SELECT GAME MODE";
    int titleFs = 84;
    int titleW  = (int)MeasureTextEx(UI_GetFont(), titleTxt, (float)titleFs, 1.0f).x;
    UI_DrawTitle(titleTxt, g_screenW/2 - titleW/2, 70, titleFs, UI_GOLD);

    // Cards are sized as a fraction of the screen so they fill the page in
    // fullscreen mode rather than huddling near the top.
    int bw  = (int)(g_screenW * 0.55f);
    int bh  = (int)(g_screenH * 0.20f);
    int gap = 40;
    int totalH = 3 * bh + 2 * gap;
    int by = g_screenH/2 - totalH/2 + 60;
    int bx = g_screenW/2 - bw/2;
    Rectangle r1 = {bx, by, bw, bh};
    Rectangle r2 = {bx, by + bh + gap, bw, bh};
    Rectangle r3 = {bx, by + 2*(bh+gap), bw, bh};

    bool h1 = CheckCollisionPointRec(GetMousePosition(), r1);
    bool h2 = CheckCollisionPointRec(GetMousePosition(), r2);
    bool h3 = CheckCollisionPointRec(GetMousePosition(), r3);

    int hFs = 64;    // big heading font
    int dFs = 30;    // description font
    int padX = (int)(bw * 0.04f);
    int padY = (int)(bh * 0.20f);
    int descOff = (int)(bh * 0.58f);

    DrawRectangleRounded(r1, 0.2f, 12,
        (g_optMode == MODE_8BALL) ? (Color){80,150,90,255} : h1 ? UI_BG_LIGHT : UI_BG_MID);
    DrawRRLines(r1, 0.2f, 12, UI_PANEL_BORDER);
    DrawTextEx(UI_GetFont(), "8-BALL POOL", (Vector2){(float)((int)r1.x + padX), (float)((int)r1.y + padY)}, (float)(hFs), 1.0f, UI_TEXT);
    DrawTextEx(UI_GetFont(), "Solids vs Stripes. Sink the 8-ball to win.", (Vector2){(float)((int)r1.x + padX), (float)((int)r1.y + descOff)}, (float)(dFs), 1.0f, UI_TEXT_DIM);

    DrawRectangleRounded(r2, 0.2f, 12,
        (g_optMode == MODE_9BALL) ? (Color){80,150,90,255} : h2 ? UI_BG_LIGHT : UI_BG_MID);
    DrawRRLines(r2, 0.2f, 12, UI_PANEL_BORDER);
    DrawTextEx(UI_GetFont(), "9-BALL", (Vector2){(float)((int)r2.x + padX), (float)((int)r2.y + padY)}, (float)(hFs), 1.0f, UI_TEXT);
    DrawTextEx(UI_GetFont(), "Hit lowest first. Sink the 9 to win.", (Vector2){(float)((int)r2.x + padX), (float)((int)r2.y + descOff)}, (float)(dFs), 1.0f, UI_TEXT_DIM);

    DrawRectangleRounded(r3, 0.2f, 12,
        (g_optMode == MODE_PRACTICE) ? (Color){80,150,90,255} : h3 ? UI_BG_LIGHT : UI_BG_MID);
    DrawRRLines(r3, 0.2f, 12, UI_PANEL_BORDER);
    DrawTextEx(UI_GetFont(), "PRACTICE", (Vector2){(float)((int)r3.x + padX), (float)((int)r3.y + padY)}, (float)(hFs), 1.0f, UI_TEXT);
    DrawTextEx(UI_GetFont(), "Free shots, not many rules. Trickshot sandbox.", (Vector2){(float)((int)r3.x + padX), (float)((int)r3.y + descOff)}, (float)(dFs), 1.0f, UI_TEXT_DIM);

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        if (h1) g_optMode = MODE_8BALL;
        else if (h2) g_optMode = MODE_9BALL;
        else if (h3) g_optMode = MODE_PRACTICE;
    }

    if (UI_Button((UIButton){{40, g_screenH - 70, 140, 48}, "< BACK", false, false})) {
        FadeTo(SCREEN_MENU);
    }
}

static void DrawOptions(void) {
    UI_DrawGradientBG(g_screenW, g_screenH);

    // Big centred title
    const char* titleTxt = "OPTIONS";
    int titleFs = 84;
    int titleW  = (int)MeasureTextEx(UI_GetFont(), titleTxt, (float)titleFs, 1.0f).x;
    UI_DrawTitle(titleTxt, g_screenW/2 - titleW/2, 90, titleFs, UI_GOLD);

    // AI DIFFICULTY heading - bigger and centred just above the buttons
    const char* hdrTxt = "AI DIFFICULTY";
    int hdrFs = 44;
    int hdrW  = (int)MeasureTextEx(UI_GetFont(), hdrTxt, (float)hdrFs, 1.0f).x;
    int hdrY  = g_screenH/2 - 180;
    DrawTextEx(UI_GetFont(), hdrTxt,
               (Vector2){(float)(g_screenW/2 - hdrW/2), (float)hdrY},
               (float)hdrFs, 1.0f, UI_TEXT);

    // Difficulty buttons - sized as a fraction of the screen so they fill out
    // the centre of the page in fullscreen mode rather than looking tiny.
    int bw  = 360;
    int bh  = 110;
    int gap = 32;
    int by  = hdrY + 90;
    int bx  = g_screenW/2 - (bw*3 + gap*2)/2;
    const char* labels[3] = {"EASY", "MEDIUM", "HARD"};
    AIDifficulty diffs[3] = {AI_EASY, AI_MEDIUM, AI_HARD};
    int labelFs = 40;
    for (int i = 0; i < 3; i++) {
        Rectangle r = {bx + i*(bw+gap), by, bw, bh};
        bool sel = (g_optDifficulty == diffs[i]);
        bool h = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.35f, 10,
            sel ? (Color){80,150,90,255} : h ? UI_BG_LIGHT : UI_BG_MID);
        DrawRRLines(r, 0.35f, 10, UI_PANEL_BORDER);
        int tw = (int)MeasureTextEx(UI_GetFont(), labels[i], (float)labelFs, 1.0f).x;
        DrawTextEx(UI_GetFont(), labels[i],
                   (Vector2){(float)((int)(r.x + r.width/2  - tw/2)),
                              (float)((int)(r.y + r.height/2 - labelFs/2))},
                   (float)labelFs, 1.0f, UI_TEXT);
        if (h && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) g_optDifficulty = diffs[i];
    }

    // DISPLAY section + FULLSCREEN toggle removed - the game now launches
    // locked to fullscreen via the undecorated-window setup in main(), so
    // an on/off toggle would have nothing meaningful to switch.

    if (UI_Button((UIButton){{40, g_screenH - 70, 140, 48}, "< BACK", false, false})) {
        FadeTo(SCREEN_MENU);
    }
}

static void DrawTournamentSetup(void) {
    UI_DrawGradientBG(g_screenW, g_screenH);

    // Title centred via measured width, same 84pt as Options/Mode Select.
    // The title now reflects the currently-selected game mode so it reads
    // "8-BALL TOURNAMENT" / "9-BALL TOURNAMENT" / "PRACTICE TOURNAMENT"
    // depending on whatever the player picked on the GAME MODE screen.
    const char* modeName = (g_optMode == MODE_8BALL) ? "8-BALL"   :
                           (g_optMode == MODE_9BALL) ? "9-BALL"   :
                                                       "PRACTICE";
    char titleBuf[64];
    snprintf(titleBuf, sizeof(titleBuf), "%s TOURNAMENT", modeName);
    const char* titleTxt = titleBuf;
    int titleFs = 84;
    int titleW  = (int)MeasureTextEx(UI_GetFont(), titleTxt, (float)titleFs, 1.0f).x;
    UI_DrawTitle(titleTxt, g_screenW/2 - titleW/2, 70, titleFs, UI_GOLD);
    UI_DrawTextCentered("8-PLAYER SINGLE ELIMINATION",
                        0, 180, g_screenW, 36, UI_TEXT_DIM);

    // Bigger info panel, centred
    int panelW = (int)(g_screenW * 0.50f);
    int panelH = 520;
    Rectangle panel = {g_screenW/2 - panelW/2, 260, panelW, panelH};
    UI_DrawPanel(panel, 0.1f);

    int hdrFs  = 48;
    int descFs = 28;
    DrawTextEx(UI_GetFont(), "FIELD DIFFICULTY",
               (Vector2){(float)((int)panel.x + 40), (float)((int)panel.y + 36)},
               (float)(hdrFs), 1.0f, UI_GOLD);
    DrawTextEx(UI_GetFont(), "Mix of Easy/Medium/Hard opponents.",
               (Vector2){(float)((int)panel.x + 40), (float)((int)panel.y + 110)},
               (float)(descFs), 1.0f, UI_TEXT_DIM);
    DrawTextEx(UI_GetFont(), "Final-round boss matches your difficulty.",
               (Vector2){(float)((int)panel.x + 40), (float)((int)panel.y + 150)},
               (float)(descFs), 1.0f, UI_TEXT_DIM);

    DrawTextEx(UI_GetFont(), "CHAMPION DIFFICULTY:",
               (Vector2){(float)((int)panel.x + 40), (float)((int)panel.y + 230)},
               (float)(36), 1.0f, UI_TEXT);

    // Bigger difficulty buttons inside the panel, sized to fit panel width
    int innerW = panelW - 80;       // 40px padding both sides
    int gap = 24;
    int bw = (innerW - gap*2) / 3;
    int bh = 110;
    int bx = (int)panel.x + 40;
    int by = (int)panel.y + 300;
    const char* labels[3] = {"EASY", "MEDIUM", "HARD"};
    AIDifficulty diffs[3] = {AI_EASY, AI_MEDIUM, AI_HARD};
    int labelFs = 40;
    for (int i = 0; i < 3; i++) {
        Rectangle r = {bx + i*(bw+gap), by, bw, bh};
        bool sel = (g_optDifficulty == diffs[i]);
        bool h = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.35f, 10,
            sel ? (Color){80,150,90,255} : h ? UI_BG_LIGHT : UI_BG_MID);
        DrawRRLines(r, 0.35f, 10, UI_PANEL_BORDER);
        int tw = (int)MeasureTextEx(UI_GetFont(), labels[i], (float)labelFs, 1.0f).x;
        DrawTextEx(UI_GetFont(), labels[i],
                   (Vector2){(float)((int)(r.x + r.width/2  - tw/2)),
                              (float)((int)(r.y + r.height/2 - labelFs/2))},
                   (float)labelFs, 1.0f, UI_TEXT);
        if (h && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) g_optDifficulty = diffs[i];
    }

    // Bigger BEGIN TOURNAMENT button
    if (UI_Button((UIButton){{g_screenW/2 - 260, g_screenH - 170, 520, 100},
                              "BEGIN TOURNAMENT", true, false})) {
        Tournament_Init(&g_tournament, (g_humanName[0] != 0) ? g_humanName : "Player 1", g_optDifficulty);
        g_inTournament = true;
        FadeTo(SCREEN_TOURNAMENT_BRACKET);
    }
    if (UI_Button((UIButton){{40, g_screenH - 90, 200, 68}, "< BACK", false, false})) {
        FadeTo(SCREEN_MENU);
    }
}

static void DrawBracketMatch(int x, int y, int w, int h, BracketMatch* bm, bool highlight) {
    Rectangle r = {x, y, w, h};
    Color bg = highlight ? (Color){55, 90, 60, 255} : UI_BG_MID;
    DrawRectangleRounded(r, 0.2f, 8, bg);
    DrawRRLines(r, 0.2f, 8, highlight ? UI_GREEN : UI_PANEL_BORDER);
    // Winner name in gold, loser name dimmed - winner side also gets a green
    // check mark drawn with raylib primitives. The numeric scores that used
    // to live on the right edge were removed at request - the visual cues
    // (gold + check) already identify the winner unambiguously.
    Color c1 = (bm->winnerIdx == 0) ? UI_GOLD : UI_TEXT;
    Color c2 = (bm->winnerIdx == 1) ? UI_GOLD : UI_TEXT;
    if (bm->winnerIdx == 1) c1 = UI_TEXT_DIM;
    if (bm->winnerIdx == 0) c2 = UI_TEXT_DIM;
    int fs = 30;
    DrawTextEx(UI_GetFont(), bm->p1Name[0] ? bm->p1Name : "TBD",
               (Vector2){(float)(x + 18), (float)(y + 16)}, (float)(fs), 1.0f, c1);
    DrawTextEx(UI_GetFont(), bm->p2Name[0] ? bm->p2Name : "TBD",
               (Vector2){(float)(x + 18), (float)(y + h - fs - 14)}, (float)(fs), 1.0f, c2);
    if (bm->winnerIdx >= 0) {
        // Draw a check mark right-aligned on the winning row using two
        // raylib line segments. Drawing the check shape avoids depending on
        // any particular font glyph being present.
        int cy = (bm->winnerIdx == 0) ? (y + 16 + fs/2)
                                      : (y + h - fs/2 - 14);
        int cx = x + w - 40;
        Color ck = UI_GREEN;
        DrawLineEx((Vector2){(float)(cx - 16), (float)(cy + 2)},
                   (Vector2){(float)(cx - 4),  (float)(cy + 14)}, 5.0f, ck);
        DrawLineEx((Vector2){(float)(cx - 4),  (float)(cy + 14)},
                   (Vector2){(float)(cx + 18), (float)(cy - 12)}, 5.0f, ck);
    }
}

static void DrawTournamentBracket(void) {
    UI_DrawGradientBG(g_screenW, g_screenH);

    // Big centred title (84pt to match Options / Mode Select).
    // We also show the active game mode just under the round name so the
    // user always knows which tournament they're in (8-BALL / 9-BALL / etc).
    // Practice mode falls back to 8-Ball under the hood (see the human-match
    // setup further down), so we display "8-BALL" rather than "PRACTICE" to
    // match what is actually being played.
    char title[64];
    sprintf(title, "%s", Tournament_RoundName(g_tournament.round));
    int titleFs = 84;
    int titleW  = (int)MeasureTextEx(UI_GetFont(), title, (float)titleFs, 1.0f).x;
    UI_DrawTitle(title, g_screenW/2 - titleW/2, 60, titleFs, UI_GOLD);

    const char* modeName = (g_optMode == MODE_9BALL) ? "9-BALL TOURNAMENT"
                                                     : "8-BALL TOURNAMENT";
    UI_DrawTextCentered(modeName, 0, 150, g_screenW, 28, UI_TEXT_DIM);

    // Bracket card geometry scaled up. Quarterfinals get the leftmost column,
    // semis sit mid-screen, finals to the right. Cards are now ~3x the area.
    int mw  = 420;
    int mh  = 130;
    int gap = 40;
    int cx  = 80;
    int cy  = 200;
    for (int i = 0; i < 4; i++) {
        bool hi = (g_tournament.round == 0 &&
                   g_tournament.matches[i].winnerIdx < 0 &&
                   g_tournament.matches[i].needsHumanPlay);
        DrawBracketMatch(cx, cy + i*(mh+gap), mw, mh, &g_tournament.matches[i], hi);
    }
    int sx = cx + mw + 100, sy = cy + (mh+gap)/2;
    for (int i = 0; i < 2; i++) {
        bool hi = (g_tournament.round == 1 &&
                   g_tournament.matches[4+i].winnerIdx < 0 &&
                   g_tournament.matches[4+i].needsHumanPlay);
        DrawBracketMatch(sx, sy + i*(mh+gap)*2, mw, mh, &g_tournament.matches[4+i], hi);
    }
    int fx = sx + mw + 100, fy = cy + (mh+gap)*3/2;
    bool hif = (g_tournament.round == 2 &&
                g_tournament.matches[6].winnerIdx < 0 &&
                g_tournament.matches[6].needsHumanPlay);
    DrawBracketMatch(fx, fy, mw, mh, &g_tournament.matches[6], hif);

    // Bigger champion banner
    if (g_tournament.round >= 3 && g_tournament.matches[6].winnerIdx >= 0) {
        BracketMatch* fin = &g_tournament.matches[6];
        const char* champ = (fin->winnerIdx == 0) ? fin->p1Name : fin->p2Name;
        Rectangle banner = {fx + mw + 60, fy - 30, 480, 180};
        DrawRectangleRounded(banner, 0.2f, 12, (Color){80,60,15,255});
        DrawRRLines(banner, 0.2f, 12, UI_GOLD);
        DrawTextEx(UI_GetFont(), "CHAMPION",
                   (Vector2){(float)((int)banner.x + 40), (float)((int)banner.y + 30)},
                   (float)(40), 1.0f, UI_GOLD);
        DrawTextEx(UI_GetFont(), champ,
                   (Vector2){(float)((int)banner.x + 40), (float)((int)banner.y + 90)},
                   (float)(46), 1.0f, WHITE);
    }

    int humanIdx = Tournament_NextHumanMatch(&g_tournament);
    if (humanIdx >= 0) {
        BracketMatch* bm = &g_tournament.matches[humanIdx];
        char btext[64];
        sprintf(btext, "PLAY %s vs %s", bm->p1Name, bm->p2Name);
        // Bigger PLAY button (was 400x56) so it visually matches the rest of the page
        if (UI_Button((UIButton){{g_screenW/2 - 320, g_screenH - 170, 640, 100},
                                  btext, true, false})) {
            // Start the human match
            Game_NewMatch(&g_match,
                          (g_optMode == MODE_PRACTICE) ? MODE_8BALL : g_optMode,
                          bm->p1Name, bm->p1IsAI, bm->p1Diff,
                          bm->p2Name, bm->p2IsAI, bm->p2Diff);
            g_tournamentMatchIdx = humanIdx;
            FadeTo(SCREEN_PLAY);
        }
    } else if (Tournament_IsComplete(&g_tournament)) {
        if (UI_Button((UIButton){{g_screenW/2 - 200, g_screenH - 170, 400, 100},
                                  "BACK TO MENU", true, false})) {
            g_inTournament = false;
            FadeTo(SCREEN_MENU);
        }
    } else {
        // No human match in current round but bracket not done - auto-advance
        Tournament_AutoResolveAIMatches(&g_tournament);
    }

    if (UI_Button((UIButton){{40, g_screenH - 90, 220, 68}, "< MENU", false, false})) {
        g_inTournament = false;
        FadeTo(SCREEN_MENU);
    }
}

static void DrawGameOver(void) {
    UI_DrawGradientBG(g_screenW, g_screenH);
    static float t = 0; t += GetFrameTime();
    UI_DrawConfetti(g_screenW, g_screenH, t);

    // GAME OVER - measure the title with the actual font so it sits dead-centre
    // (the hardcoded x-offset used to push it left when the font changed).
    const char* titleStr = "GAME OVER";
    int titleFs = 96;
    int titleW = (int)MeasureTextEx(UI_GetFont(), titleStr, (float)titleFs, 1.0f).x;
    UI_DrawTitle(titleStr, g_screenW/2 - titleW/2, 130, titleFs, UI_GOLD);

    // "PLAYER WINS!" - bigger and centered.
    // Cache the winner name in a static buffer. Game_NewMatch (triggered by
    // the REMATCH button below) resets g_match.winnerIndex to -1 immediately,
    // but DrawGameOver keeps running for the ~0.33s fade-out. Without this
    // cache the headline would flicker to "Nobody WINS!" for those frames.
    // We only refresh the cache while winnerIndex is still valid, so during
    // the rematch transition the original winner stays on screen.
    static char winnerName[24] = "Nobody";
    if (g_match.winnerIndex >= 0) {
        strncpy(winnerName, g_match.players[g_match.winnerIndex].name,
                sizeof(winnerName) - 1);
        winnerName[sizeof(winnerName) - 1] = 0;
    }
    char wt[80];
    sprintf(wt, "%s WINS!", winnerName);
    UI_DrawTextCentered(wt, 0, 260, g_screenW, 68, UI_GOLD);

    // Bigger buttons, also re-centred as a pair
    int bw = 340, bh = 80, gap = 40;
    int pairW = bw * 2 + gap;
    int btnY = g_screenH/2 + 100;
    if (UI_Button((UIButton){{g_screenW/2 - pairW/2, btnY, bw, bh},
                              "REMATCH", true, false})) {
        // IMPORTANT: Game_NewMatch starts with memset(m, 0, sizeof(*m)) which
        // would zero out the very name buffers we'd pass it if we used
        // g_match.players[i].name directly (they alias g_match). So copy the
        // names and config OUT of g_match into local stack buffers first,
        // then call Game_NewMatch with those locals. This preserves the names
        // the player entered across rematches.
        char p1[24], p2[24];
        strncpy(p1, g_match.players[0].name, 23); p1[23] = 0;
        strncpy(p2, g_match.players[1].name, 23); p2[23] = 0;
        // Defaults if the stored name is empty:
        //   P1 -> "Player 1"
        //   P2 -> "Player 2"  (or "CPU" if this was a Quick Match vs the AI)
        if (p1[0] == 0) { strncpy(p1, "Player 1", 23); p1[23] = 0; }
        if (p2[0] == 0) {
            const char* def = g_match.players[1].isAI ? "CPU" : "Player 2";
            strncpy(p2, def, 23); p2[23] = 0;
        }
        GameMode      mode  = g_match.mode;
        bool          p1AI  = g_match.players[0].isAI;
        AIDifficulty  p1Dif = g_match.players[0].difficulty;
        bool          p2AI  = g_match.players[1].isAI;
        AIDifficulty  p2Dif = g_match.players[1].difficulty;
        Game_NewMatch(&g_match, mode,
                      p1, p1AI, p1Dif,
                      p2, p2AI, p2Dif);
        FadeTo(SCREEN_PLAY);
    }
    if (UI_Button((UIButton){{g_screenW/2 - pairW/2 + bw + gap, btnY, bw, bh},
                              "MAIN MENU", false, false})) {
        FadeTo(SCREEN_MENU);
    }
}

// =============================================================
//  Main
// =============================================================
int main(void) {
    SetRandomSeed((unsigned)time(NULL));
    // Window is UNDECORATED (no title bar -> no minimize/maximize/close
    // buttons) and sized to fill the monitor. Combined with no resize flag,
    // there is no way for the user to escape fullscreen via the window chrome.
    // Use the QUIT button on the main menu (or Alt+F4) to exit the game.
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(DEFAULT_W, DEFAULT_H, "Caribbean Pools Pro — 3D Pool");
    SetTargetFPS(FPS_TARGET);
    SetExitKey(0); // ESC handled per-screen

    // Grow the window to the monitor's full size and pin it to (0,0).
    {
        int mon = GetCurrentMonitor();
        SetWindowSize(GetMonitorWidth(mon), GetMonitorHeight(mon));
        SetWindowPosition(0, 0);
    }

    Audio_Init();
    Commentary_Init();
    UI_Init();
    Render_Init();

    g_camera.position   = (Vector3){0, 28, 5.5f};
    g_camera.target     = (Vector3){0, TABLE_TOP, 0};
    g_camera.up         = (Vector3){0, 1, 0};
    g_camera.fovy       = 52.0f;
    g_camera.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        HandleResize();
        Commentary_Update(dt);
        UpdateFade(dt);

        // F11 fullscreen toggle removed - the game is locked to fullscreen now.

        if (g_screen == SCREEN_PLAY) UpdateMatch(dt);
        else                         EnsureCursorVisible();

        BeginDrawing();
        ClearBackground((Color){8, 6, 10, 255});
        switch (g_screen) {
            case SCREEN_MENU:               DrawMainMenu();           break;
            case SCREEN_MODE_SELECT:        DrawModeSelect();         break;
            case SCREEN_OPTIONS:            DrawOptions();            break;
            case SCREEN_TOURNAMENT_SETUP:   DrawTournamentSetup();    break;
            case SCREEN_TOURNAMENT_BRACKET: DrawTournamentBracket();  break;
            case SCREEN_PLAY:               DrawMatchScreen();        break;
            case SCREEN_OVER:               DrawGameOver();           break;
        }
        UI_DrawFadeOverlay(g_screenW, g_screenH, g_fadeAlpha);
        EndDrawing();
    }

    Audio_Shutdown();
    CloseWindow();
    return 0;
}