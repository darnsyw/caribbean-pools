#ifndef POOL_UI_H
#define POOL_UI_H

#include "common.h"

// Color palette
extern Color UI_BG_DARK;
extern Color UI_BG_MID;
extern Color UI_BG_LIGHT;
extern Color UI_ACCENT;
extern Color UI_ACCENT_DIM;
extern Color UI_GOLD;
extern Color UI_TEXT;
extern Color UI_TEXT_DIM;
extern Color UI_GREEN;
extern Color UI_RED;
extern Color UI_PANEL;
extern Color UI_PANEL_BORDER;

typedef struct {
    Rectangle rect;
    const char* label;
    bool primary;     // gold accent
    bool danger;      // red accent
} UIButton;

void UI_Init(void);
Font UI_GetFont(void);
void UI_DrawGradientBG(int w, int h);
void UI_DrawPanel(Rectangle r, float roundness);
void UI_DrawTitle(const char* text, int x, int y, int size, Color tint);
bool UI_Button(UIButton b);
void UI_DrawTextCentered(const char* text, int x, int y, int w, int size, Color c);
void UI_DrawTextRightAligned(const char* text, int x, int y, int size, Color c);
void UI_DrawProgressBar(Rectangle r, float fill, Color fillColor);
void UI_DrawPowerMeter(int x, int y, int w, int h, float power, float maxPower);
void UI_DrawTurnIndicator(int x, int y, const char* name, float t);
void UI_DrawConfetti(int w, int h, float t);
void UI_DrawBallIcon(int cx, int cy, int radius, int number, Color baseColor);
void UI_DrawScoreboard(int w, const Match* m);
void UI_DrawBallTray(int x, int y, const Match* m);
void UI_DrawDashedLine2D(Vector2 a, Vector2 b, float thickness, float dashLen, Color c);
void UI_DrawAimGuide2D(const Match* m, Camera3D camera);
void UI_DrawBallNumbers2D(const Match* m, Camera3D camera);
void UI_DrawHelpHint(int w, int h, const char* hint);
void UI_DrawFadeOverlay(int w, int h, float alpha);

#endif