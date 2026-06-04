#include "ui.h"
#include "ball.h"

// ---------- Custom UI font ----------
static Font g_uiFont = { 0 };

static const char* g_uiFontCandidates[] = {
    "C:\\Windows\\Fonts\\segoeuib.ttf",
    "C:\\Windows\\Fonts\\segoeui.ttf",
    "C:\\Windows\\Fonts\\arialbd.ttf",
    "C:\\Windows\\Fonts\\arial.ttf",
    "C:\\Windows\\Fonts\\verdanab.ttf",
    "/Library/Fonts/Arial.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    NULL
};

static void UI_LoadCustomFont(void) {
    for (int i = 0; g_uiFontCandidates[i]; i++) {
        if (FileExists(g_uiFontCandidates[i])) {
            g_uiFont = LoadFontEx(g_uiFontCandidates[i], 64, NULL, 0);
            if (g_uiFont.texture.id != 0) {
                SetTextureFilter(g_uiFont.texture, TEXTURE_FILTER_BILINEAR);
                return;
            }
        }
    }
    g_uiFont = GetFontDefault();
}


Color UI_BG_DARK     = {12, 14, 22, 255};
Color UI_BG_MID      = {22, 28, 42, 255};
Color UI_BG_LIGHT    = {38, 48, 70, 255};
Color UI_ACCENT      = {80, 180, 255, 255};
Color UI_ACCENT_DIM  = {40, 90, 130, 255};
Color UI_GOLD        = {245, 200, 80, 255};
Color UI_TEXT        = {240, 240, 245, 255};
Color UI_TEXT_DIM    = {160, 165, 180, 255};
Color UI_GREEN       = {100, 220, 130, 255};
Color UI_RED         = {235, 95, 95, 255};
Color UI_PANEL       = {18, 22, 34, 230};
Color UI_PANEL_BORDER = {70, 90, 130, 200};

void UI_Init(void) {
    UI_LoadCustomFont();
}

Font UI_GetFont(void) { return g_uiFont; }

void UI_DrawGradientBG(int w, int h) {
    DrawRectangleGradientV(0, 0, w, h, UI_BG_DARK, UI_BG_MID);
    // Decorative diagonal lines for depth
    for (int i = 0; i < 8; i++) {
        DrawLine(0, i * 90, w, i * 90 - 200, (Color){255, 255, 255, 4});
    }
}

void UI_DrawPanel(Rectangle r, float roundness) {
    DrawRectangleRounded(r, roundness, 12, UI_PANEL);
    DrawRRLines(r, roundness, 12, UI_PANEL_BORDER);
}

void UI_DrawTitle(const char* text, int x, int y, int size, Color tint) {
    // Drop shadow
    DrawTextEx(g_uiFont, text, (Vector2){(float)(x + 3), (float)(y + 4)}, (float)(size), 1.0f, (Color){0, 0, 0, 200});
    // Slight glow ring
    for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
        if (dx == 0 && dz == 0) continue;
        DrawTextEx(g_uiFont, text, (Vector2){(float)(x + dx), (float)(y + dz)}, (float)(size), 1.0f, (Color){tint.r, tint.g, tint.b, 30});
    }
    DrawTextEx(g_uiFont, text, (Vector2){(float)(x), (float)(y)}, (float)(size), 1.0f, tint);
}

bool UI_Button(UIButton b) {
    Vector2 mp = GetMousePosition();
    bool hover = CheckCollisionPointRec(mp, b.rect);
    bool pressed = hover && IsMouseButtonDown(MOUSE_LEFT_BUTTON);
    bool clicked = hover && IsMouseButtonReleased(MOUSE_LEFT_BUTTON);

    Color base, edge, txt;
    if (b.danger) {
        base = pressed ? (Color){180, 50, 50, 255} : hover ? (Color){220, 75, 75, 255} : (Color){150, 40, 40, 255};
        edge = (Color){255, 130, 130, 255};
        txt  = WHITE;
    } else if (b.primary) {
        base = pressed ? (Color){230, 175, 50, 255} : hover ? (Color){255, 215, 95, 255} : (Color){200, 155, 50, 255};
        edge = (Color){255, 230, 140, 255};
        txt  = (Color){25, 20, 5, 255};
    } else {
        base = pressed ? (Color){45, 80, 130, 255} : hover ? (Color){70, 110, 170, 255} : (Color){38, 60, 100, 255};
        edge = (Color){120, 170, 230, 255};
        txt  = WHITE;
    }
    Rectangle r = b.rect;
    if (pressed) { r.y += 2; }
    DrawRectangleRounded(r, 0.35f, 10, base);
    // Top highlight
    DrawRectangleRounded((Rectangle){r.x, r.y, r.width, r.height * 0.5f}, 0.6f, 10,
                          (Color){255, 255, 255, hover ? 35 : 18});
    DrawRRLines(r, 0.35f, 10, edge);
    int fs = 28;
    int tw = (int)MeasureTextEx(g_uiFont, b.label, (float)(fs), 1.0f).x;
    DrawTextEx(g_uiFont, b.label, (Vector2){(float)((int)(r.x + r.width/2 - tw/2)), (float)((int)(r.y + r.height/2 - fs/2))}, (float)(fs), 1.0f, txt);
    return clicked;
}

void UI_DrawTextCentered(const char* text, int x, int y, int w, int size, Color c) {
    int tw = (int)MeasureTextEx(g_uiFont, text, (float)(size), 1.0f).x;
    DrawTextEx(g_uiFont, text, (Vector2){(float)(x + w/2 - tw/2), (float)(y)}, (float)(size), 1.0f, c);
}

void UI_DrawTextRightAligned(const char* text, int x, int y, int size, Color c) {
    int tw = (int)MeasureTextEx(g_uiFont, text, (float)(size), 1.0f).x;
    DrawTextEx(g_uiFont, text, (Vector2){(float)(x - tw), (float)(y)}, (float)(size), 1.0f, c);
}

void UI_DrawProgressBar(Rectangle r, float fill, Color fillColor) {
    DrawRectangleRounded(r, 0.5f, 8, (Color){25, 30, 45, 230});
    DrawRRLines(r, 0.5f, 8, UI_PANEL_BORDER);
    fill = Clamp(fill, 0, 1);
    Rectangle f = {r.x + 2, r.y + 2, (r.width - 4) * fill, r.height - 4};
    DrawRectangleRounded(f, 0.5f, 8, fillColor);
}

void UI_DrawPowerMeter(int x, int y, int w, int h, float power, float maxPower) {
    DrawRectangleRounded((Rectangle){x, y, w, h}, 0.3f, 8, (Color){15, 20, 30, 230});
    DrawRRLines((Rectangle){x, y, w, h}, 0.3f, 8, UI_PANEL_BORDER);
    float f = Clamp(power / maxPower, 0, 1);
    int fillH = (int)((h - 8) * f);
    // Gradient color: green -> yellow -> red as power rises
    Color top, bot;
    if (f < 0.5f) {
        float t = f * 2;
        top = (Color){(unsigned char)(80 + t*150), 220, 100, 255};
        bot = top;
    } else {
        float t = (f - 0.5f) * 2;
        top = (Color){(unsigned char)(230 + t*25), (unsigned char)(220 - t*180), (unsigned char)(50 - t*40), 255};
        bot = top;
    }
    DrawRectangleGradientV(x + 4, y + h - 4 - fillH, w - 8, fillH,
                            top, (Color){bot.r/2, bot.g/2, bot.b/2, 255});
    // Tick marks
    for (int i = 1; i < 5; i++) {
        int ty = y + (h * i) / 5;
        DrawLine(x + 4, ty, x + w - 4, ty, (Color){255, 255, 255, 50});
    }
    DrawTextEx(g_uiFont, "POWER", (Vector2){(float)(x - 10), (float)(y - 36)}, (float)(26), 1.0f, UI_TEXT);
}

void UI_DrawTurnIndicator(int x, int y, const char* name, float t) {
    float pulse = 0.7f + 0.3f * sinf(t * 4.0f);
    Color c = (Color){UI_GOLD.r, UI_GOLD.g, UI_GOLD.b, (unsigned char)(255 * pulse)};
    DrawCircle(x, y, 8, c);
    DrawCircleLines(x, y, 12 * pulse, c);
    DrawTextEx(g_uiFont, name, (Vector2){(float)(x + 18), (float)(y - 12)}, (float)(22), 1.0f, UI_GOLD);
}

void UI_DrawConfetti(int w, int h, float t) {
    // Falling colored squares for the win screen
    for (int i = 0; i < 80; i++) {
        float seed = (float)i;
        float x = fmodf(seed * 137.5f + t * 60.0f * (1.0f + sinf(seed)), w);
        float y = fmodf(seed * 53.7f + t * (120.0f + (i % 5) * 30.0f), h + 40) - 40;
        float rot = t * 4.0f + seed;
        Color cols[5] = {UI_GOLD, UI_ACCENT, UI_GREEN, UI_RED, WHITE};
        Color c = cols[i % 5];
        Rectangle r = {x, y, 8, 12};
        Vector2 origin = {4, 6};
        DrawRectanglePro(r, origin, rot * RAD2DEG, c);
    }
}

void UI_DrawBallIcon(int cx, int cy, int radius, int number, Color baseColor) {
    DrawCircle(cx, cy, radius, baseColor);
    // Stripe band
    if (number >= 9 && number <= 15) {
        DrawRectangle(cx - radius, cy - radius/3, radius*2, (radius*2)/3, baseColor);
        DrawRectangle(cx - radius, cy - radius, radius*2, radius/3 + 1,
                      (Color){250, 248, 240, 255});
        DrawRectangle(cx - radius, cy + radius/3 - 1, radius*2, radius/3 + 1,
                      (Color){250, 248, 240, 255});
    }
    // Number disc
    if (number > 0) {
        int dr = (radius * 7) / 10;
        DrawCircle(cx, cy, dr, (Color){250, 248, 240, 255});
        char num[16]; sprintf(num, "%d", number);
        int fs = (number >= 10) ? (dr + 2) : (dr + 4);
        if (fs < 10) fs = 10;
        int tw = (int)MeasureTextEx(g_uiFont, num, (float)(fs), 1.0f).x;
        DrawTextEx(g_uiFont, num, (Vector2){(float)(cx - tw/2), (float)(cy - fs/2)}, (float)(fs), 1.0f, BLACK);
    }
    // Subtle highlight
    DrawCircle(cx - radius/3, cy - radius/3, radius/4, (Color){255, 255, 255, 120});
    DrawCircleLines(cx, cy, radius, (Color){0, 0, 0, 90});
}

void UI_DrawBallTray(int x, int y, const Match* m) {
    // Two trays — one per player — showing pocketed balls
    int slotR = 14;
    int spacing = 32;
    for (int p = 0; p < 2; p++) {
        int trayX = (p == 0) ? x : x + 380;
        // Panel background
        Rectangle tray = {trayX, y, 360, 40};
        DrawRectangleRounded(tray, 0.4f, 8, (Color){15, 20, 30, 200});
        DrawRRLines(tray, 0.4f, 8, UI_PANEL_BORDER);
        // Find balls pocketed by this player's type
        int placed = 0;
        BallType pt = m->players[p].type;
        for (int i = 1; i < m->ballCount; i++) {
            if (i == 8) continue;
            if (!m->balls[i].pocketed) continue;
            // 8-ball mode: only show this type
            if (m->mode == MODE_8BALL && pt != TYPE_NONE && m->balls[i].type != pt) continue;
            // 9-ball mode: every pocketed ball goes to whichever player actually
            // sank it (recorded in pocketedBy when the ball drops). This is the
            // fix for: pocketing two balls on the break used to split them by
            // ball number (1-4 to p0, 5-9 to p1) so each tray got one. Now both
            // correctly go to the breaker's tray.
            if (m->mode == MODE_9BALL) {
                if (m->balls[i].pocketedBy != p) continue;
            }
            int cx = trayX + 20 + placed * spacing;
            int cy = y + 20;
            UI_DrawBallIcon(cx, cy, slotR, i, Ball_ColorFor(i));
            placed++;
            if (placed >= 10) break;
        }
    }
}

void UI_DrawScoreboard(int w, const Match* m) {
    Rectangle panel = {10, 10, w - 20, 96};
    UI_DrawPanel(panel, 0.2f);
    float t = GetTime();
    for (int p = 0; p < 2; p++) {
        int x = (p == 0) ? 30 : w/2 + 30;
        bool active = (p == m->currentPlayer);
        Color nameCol = active ? UI_GOLD : UI_TEXT;
        if (active) UI_DrawTurnIndicator(x - 12, 35, m->players[p].name, t);
        else        DrawTextEx(g_uiFont, m->players[p].name, (Vector2){(float)(x), (float)(22)}, (float)(34), 1.0f, nameCol);

        const char* tlabel = "OPEN";
        Color tcol = UI_TEXT_DIM;
        if (m->mode == MODE_9BALL) {
            tlabel = "9-BALL";
            tcol = UI_ACCENT;
        } else {
            if (m->players[p].type == TYPE_SOLID)  { tlabel = "SOLIDS";  tcol = (Color){240, 200, 30, 255}; }
            if (m->players[p].type == TYPE_STRIPE) { tlabel = "STRIPES"; tcol = (Color){240, 115, 25, 255}; }
        }
        DrawTextEx(g_uiFont, tlabel, (Vector2){(float)(x), (float)(62)}, (float)(22), 1.0f, tcol);
        char rem[32];
        if (m->mode == MODE_8BALL)
            sprintf(rem, "Remaining: %d", m->players[p].ballsRemaining);
        else
            sprintf(rem, "Target: %d", m->targetBallNumber > 0 ? m->targetBallNumber : 0);
        DrawTextEx(g_uiFont, rem, (Vector2){(float)(x + 170), (float)(64)}, (float)(20), 1.0f, UI_TEXT_DIM);
        if (m->players[p].fouls > 0) {
            char ftxt[32]; sprintf(ftxt, "Fouls: %d", m->players[p].fouls);
            DrawTextEx(g_uiFont, ftxt, (Vector2){(float)(x + 350), (float)(64)}, (float)(20), 1.0f, UI_RED);
        }
        if (m->players[p].isAI) {
            const char* dl = m->players[p].difficulty == AI_EASY ? "AI: EASY" :
                             m->players[p].difficulty == AI_MEDIUM ? "AI: MEDIUM" : "AI: HARD";
            DrawTextEx(g_uiFont, dl, (Vector2){(float)(x + 270), (float)(28)}, (float)(16), 1.0f, UI_ACCENT);
        }
    }
    // Phase indicator: a small pill sitting just LEFT of the centre divider so
    // it doesn't sit on top of Player 2's name (which starts at w/2+30). The
    // pill's right edge lands 10px before the divider, leaving the right half
    // of the scoreboard clean for the second player's row.
    const char* phaseTxt =
        m->phase == PHASE_BREAK ? "BREAK" :
        m->phase == PHASE_OPEN  ? "OPEN TABLE" :
        m->phase == PHASE_PLAY  ? "IN PLAY" : "GAME OVER";
    int phaseFs = 20;
    int phaseW  = (int)MeasureTextEx(g_uiFont, phaseTxt, (float)(phaseFs), 1.0f).x + 30;
    int phaseX  = w/2 - phaseW - 10;
    DrawRectangleRounded((Rectangle){phaseX, 4, phaseW, 28}, 0.6f, 6,
                         (Color){0, 0, 0, 180});
    DrawTextEx(g_uiFont, phaseTxt, (Vector2){(float)(phaseX + 15), (float)(8)}, (float)(phaseFs), 1.0f, UI_GREEN);
    if (m->shot == SHOT_BIH) {
        // Standalone banner sitting clearly BELOW the ball tray.
        // Scoreboard ends at y=80. Ball tray is drawn at y=110 with height 40,
        // so it ends at y=150. We park the BIH banner at y=165 (15px gap) so
        // the tray never clips the gold banner from above.
        const char* bihTxt = "BALL IN HAND - WASD/Arrows to move, ENTER to confirm";
        int bihFs = 16;
        int bihW  = (int)MeasureTextEx(g_uiFont, bihTxt, (float)(bihFs), 1.0f).x + 28;
        int bihX  = w/2 - bihW/2;
        int bihY  = 165;
        DrawRectangleRounded((Rectangle){bihX, bihY, bihW, 28}, 0.5f, 8,
                             (Color){25, 20, 5, 220});
        DrawRRLines((Rectangle){bihX, bihY, bihW, 28}, 0.5f, 8, UI_GOLD);
        DrawTextEx(g_uiFont, bihTxt, (Vector2){(float)(bihX + 14), (float)(bihY + 6)}, (float)(bihFs), 1.0f, UI_GOLD);
    }
}

void UI_DrawDashedLine2D(Vector2 a, Vector2 b, float thickness, float dashLen, Color c) {
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = sqrtf(dx*dx + dy*dy);
    if (len < 0.5f) return;
    int dashes = (int)(len / dashLen);
    if (dashes < 2) dashes = 2;
    for (int i = 0; i < dashes; i++) {
        if (i & 1) continue;
        float t1 = (float)i / dashes;
        float t2 = (float)(i+1) / dashes;
        DrawLineEx((Vector2){a.x + dx*t1, a.y + dy*t1},
                   (Vector2){a.x + dx*t2, a.y + dy*t2},
                   thickness, c);
    }
}

void UI_DrawAimGuide2D(const Match* m, Camera3D camera) {
    if (m->shot != SHOT_AIM) return;
    if (m->phase == PHASE_DONE) return;
    if (m->balls[0].pocketed) return;
    Vector3 from3 = m->balls[0].pos;
    Vector3 to3   = { from3.x + cosf(m->aimAngle) * 14.0f,
                      from3.y,
                      from3.z + sinf(m->aimAngle) * 14.0f };
    Vector2 a = GetWorldToScreen(from3, camera);
    Vector2 e = GetWorldToScreen(to3, camera);
    UI_DrawDashedLine2D(a, e, 2.5f, 14.0f, (Color){255, 255, 255, 220});
    // small dot at the tip
    DrawCircleV(e, 5, (Color){255, 255, 255, 200});
    DrawCircleLines((int)e.x, (int)e.y, 7, (Color){255, 255, 255, 100});
}

void UI_DrawBallNumbers2D(const Match* m, Camera3D camera) {
    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        Ball b = m->balls[i];
        Vector2 sp = GetWorldToScreen(
            (Vector3){b.pos.x, b.pos.y + BALL_R*0.95f, b.pos.z}, camera);
        if (b.number == 0) {
            DrawCircle((int)sp.x, (int)sp.y, 3, (Color){200, 30, 30, 255});
            continue;
        }
        int radius = 9;
        DrawCircle((int)sp.x, (int)sp.y, radius, (Color){250, 248, 240, 255});
        DrawCircleLines((int)sp.x, (int)sp.y, radius, (Color){0,0,0,90});
        char num[3]; sprintf(num, "%d", b.number);
        int fs = (b.number >= 10) ? 11 : 13;
        int tw = (int)MeasureTextEx(g_uiFont, num, (float)(fs), 1.0f).x;
        DrawTextEx(g_uiFont, num, (Vector2){(float)((int)sp.x - tw/2), (float)((int)sp.y - fs/2)}, (float)(fs), 1.0f, (Color){15, 15, 15, 255});
    }
}

void UI_DrawHelpHint(int w, int h, const char* hint) {
    // Taller bar at the bottom + larger hint text so it reads at any window size
    DrawRectangle(0, h - 44, w, 44, (Color){0, 0, 0, 200});
    DrawTextEx(g_uiFont, hint, (Vector2){(float)(20), (float)(h - 34)},
               (float)(22), 1.0f, UI_TEXT_DIM);
}

void UI_DrawFadeOverlay(int w, int h, float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;
    DrawRectangle(0, 0, w, h, (Color){0, 0, 0, (unsigned char)(alpha * 255)});
}