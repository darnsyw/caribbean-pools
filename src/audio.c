#include "audio.h"

static GameSounds g_sfx;
static CommentaryLine g_commentary[COMMENTARY_LINES];

void Audio_Init(void) {
    InitAudioDevice();
    g_sfx.audioReady = IsAudioDeviceReady();
    if (!g_sfx.audioReady) return;
    g_sfx.brk     = LoadSound("sounds/break.wav");
    g_sfx.hit     = LoadSound("sounds/hit.wav");
    g_sfx.cushion = LoadSound("sounds/cushion.wav");
    g_sfx.pocket  = LoadSound("sounds/pocket.wav");
    g_sfx.foul    = LoadSound("sounds/foul.wav");
    g_sfx.win     = LoadSound("sounds/win.wav");
    g_sfx.cheer   = LoadSound("sounds/cheer.wav");
    g_sfx.boo     = LoadSound("sounds/boo.wav");
}

void Audio_Shutdown(void) {
    if (!g_sfx.audioReady) return;
    if (g_sfx.brk.frameCount > 0)     UnloadSound(g_sfx.brk);
    if (g_sfx.hit.frameCount > 0)     UnloadSound(g_sfx.hit);
    if (g_sfx.cushion.frameCount > 0) UnloadSound(g_sfx.cushion);
    if (g_sfx.pocket.frameCount > 0)  UnloadSound(g_sfx.pocket);
    if (g_sfx.foul.frameCount > 0)    UnloadSound(g_sfx.foul);
    if (g_sfx.win.frameCount > 0)     UnloadSound(g_sfx.win);
    if (g_sfx.cheer.frameCount > 0)   UnloadSound(g_sfx.cheer);
    if (g_sfx.boo.frameCount > 0)     UnloadSound(g_sfx.boo);
    CloseAudioDevice();
}

static void SafePlay(Sound s, float volume) {
    if (!g_sfx.audioReady || s.frameCount == 0) return;
    SetSoundVolume(s, volume);
    PlaySound(s);
}

void Audio_PlayBreak(void)               { SafePlay(g_sfx.brk, 1.0f); }
void Audio_PlayHit(float intensity)      { SafePlay(g_sfx.hit, Clamp(intensity, 0.2f, 1.0f)); }
void Audio_PlayCushion(float intensity)  { SafePlay(g_sfx.cushion, Clamp(intensity, 0.2f, 1.0f)); }
void Audio_PlayPocket(void)              { SafePlay(g_sfx.pocket, 0.9f); }
void Audio_PlayFoul(void)                { SafePlay(g_sfx.foul, 0.9f); }
void Audio_PlayWin(void)                 { SafePlay(g_sfx.win, 1.0f); }
void Audio_PlayCheer(void)               { SafePlay(g_sfx.cheer, 0.85f); }
void Audio_PlayBoo(void)                 { SafePlay(g_sfx.boo, 0.85f); }

// ---- Commentary ----
void Commentary_Init(void) {
    for (int i = 0; i < COMMENTARY_LINES; i++) g_commentary[i].ttl = 0;
}

void Commentary_Update(float dt) {
    for (int i = 0; i < COMMENTARY_LINES; i++) {
        if (g_commentary[i].ttl > 0) g_commentary[i].ttl -= dt;
        g_commentary[i].born += dt;
    }
}

void Commentary_Push(const char* fmt, ...) {
    for (int i = COMMENTARY_LINES - 1; i > 0; i--) g_commentary[i] = g_commentary[i-1];
    va_list ap; va_start(ap, fmt);
    vsnprintf(g_commentary[0].text, sizeof(g_commentary[0].text), fmt, ap);
    va_end(ap);
    g_commentary[0].ttl  = 5.0f;
    g_commentary[0].born = 0.0f;
    printf("[COMMENTARY] %s\n", g_commentary[0].text);
}

void Commentary_Draw(int screenW, int screenH) {
    (void)screenW;
    // Bottom-left commentary panel - sized bigger for readability
    int panelW = 760;
    int panelH = 130;
    int panelX = 16;
    int panelY = screenH - panelH - 56;  // sit above the help-hint bar
    bool anyText = false;
    for (int i = 0; i < COMMENTARY_LINES; i++) {
        if (g_commentary[i].ttl > 0) { anyText = true; break; }
    }
    if (!anyText) return;
    DrawRectangleRounded((Rectangle){panelX, panelY, panelW, panelH},
                         0.15f, 8, (Color){0, 0, 0, 170});
    DrawRectangle(panelX + 10, panelY + 8, 190, 28, (Color){240, 180, 60, 220});
    DrawText("COMMENTATOR", panelX + 20, panelY + 12, 20, (Color){20, 15, 5, 255});
    for (int i = 0; i < COMMENTARY_LINES; i++) {
        if (g_commentary[i].ttl <= 0) continue;
        float alpha = Clamp(g_commentary[i].ttl / 1.5f, 0, 1);
        unsigned char a = (unsigned char)(alpha * 255);
        Color c = (i == 0) ? (Color){255,255,255,a} : (Color){200,200,200,a};
        int fs = (i == 0) ? 26 : 20;
        DrawText(g_commentary[i].text, panelX + 18,
                 panelY + 46 + i * 30, fs, c);
    }
}

const char* Commentary_RandomBreak(void) {
    static const char* lines[] = {
        "And we're underway!",
        "Solid contact on the rack.",
        "Here we go - clean break.",
        "Crack! That'll wake the room up.",
        "Beautiful spread off the break.",
    };
    return lines[GetRandomValue(0, 4)];
}
const char* Commentary_RandomGoodPocket(void) {
    // No gendered pronouns - the caller prepends the player's typed name,
    // so the on-screen line reads e.g. "Player 1 - Dialed in." instead of
    // assuming "he" or "she".
    static const char* lines[] = {
        "Beautiful pocket!",
        "Dialed in.",
        "Right in the bucket.",
        "Now THAT'S how you do it.",
        "Smooth. Real smooth.",
        "Textbook execution.",
        "Cold-blooded.",
    };
    return lines[GetRandomValue(0, 6)];
}
const char* Commentary_RandomBadPocket(void) {
    static const char* lines[] = {
        "Oh - that's a gift to the opponent.",
        "Wrong colour, my friend.",
        "Easy money for the other side.",
        "That's not gonna help.",
    };
    return lines[GetRandomValue(0, 3)];
}
const char* Commentary_RandomMiss(void) {
    static const char* lines[] = {
        "Couldn't find a pocket.",
        "Empty pockets that round.",
        "Nothing to show for that one.",
        "Tough luck.",
    };
    return lines[GetRandomValue(0, 3)];
}