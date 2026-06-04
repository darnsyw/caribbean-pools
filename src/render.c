
#include "render.h"
#include "rlgl.h"   // for rlDisableDepthTest / rlEnableDepthTest

void Render_Init(void) {}

void Render_UpdateCamera(Camera3D* camera, const Match* m) {
    (void)m;
    camera->position = (Vector3){0, 28.0f, 5.5f};
    camera->target   = (Vector3){0, TABLE_TOP, 0};
    camera->up       = (Vector3){0, 1, 0};
    camera->fovy     = 52.0f;
}

void Render_DrawRoom(void) {
    // Floor only - kept simple and out of the camera's way.
    for (int i = -3; i <= 3; i++) {
        for (int j = -3; j <= 3; j++) {
            Color c = ((i + j) & 1) ? (Color){65, 45, 25, 255} : (Color){55, 38, 22, 255};
            DrawCube((Vector3){i*8.0f, -0.05f, j*8.0f}, 8.0f, 0.1f, 8.0f, c);
        }
    }
}

void Render_DrawTable(const Match* m) {
    Color legCol = {60, 35, 20, 255};
    float lx = TABLE_HALF_LEN - 1.2f, lz = TABLE_HALF_WID - 0.8f;
    // Legs are LOWER + SHORTER than before so their top face sits a comfortable
    // 0.1 below the felt's bottom face. Previously the leg-top (y=0.8) and
    // felt-top (y=0.8) were at exactly the same depth, which z-fights and
    // produced striped square artifacts at the camera-near legs (right beside
    // the bottom corner + side pockets).
    float legTop = TABLE_TOP - 0.20f;        // y = 0.60, well below felt top
    float legH   = 0.65f;
    float legY   = legTop - legH * 0.5f;     // cube center
    DrawCube((Vector3){-lx, legY, -lz}, 0.7f, legH, 0.7f, legCol);
    DrawCube((Vector3){ lx, legY, -lz}, 0.7f, legH, 0.7f, legCol);
    DrawCube((Vector3){-lx, legY,  lz}, 0.7f, legH, 0.7f, legCol);
    DrawCube((Vector3){ lx, legY,  lz}, 0.7f, legH, 0.7f, legCol);
    DrawCube((Vector3){0,  legY, -lz}, 0.7f, legH, 0.7f, legCol);
    DrawCube((Vector3){0,  legY,  lz}, 0.7f, legH, 0.7f, legCol);
    // Felt - bright pool blue
    DrawCube((Vector3){0, TABLE_TOP - 0.05f, 0},
             TABLE_HALF_LEN*2, 0.1f, TABLE_HALF_WID*2,
             (Color){45, 130, 215, 255});
    // Subtle felt highlight
    DrawCube((Vector3){0, TABLE_TOP - 0.04f, 0},
             TABLE_HALF_LEN*1.95f, 0.005f, TABLE_HALF_WID*1.95f,
             (Color){80, 165, 240, 60});

    // Head string ("break line") - SOLID WHITE so it's clearly visible
    // against the bright blue felt, like a real headstring marker. The
    // little circle on the line is the head spot.
    DrawCube((Vector3){KITCHEN_X_MAX, TABLE_TOP + 0.001f, 0},
             0.16f, 0.004f, TABLE_HALF_WID * 2 - 0.2f,
             (Color){255, 255, 255, 255});
    DrawCircle3D((Vector3){KITCHEN_X_MAX, TABLE_TOP + 0.005f, 0},
                 0.18f, (Vector3){1, 0, 0}, 90,
                 (Color){255, 255, 255, 255});
    // Rails (mahogany with darker top edge)
    Color rail = {85, 35, 20, 255};
    Color railTop = {130, 65, 35, 255};
    float ry = TABLE_TOP + RAIL_H/2;
    DrawCube((Vector3){0, ry, -TABLE_HALF_WID - RAIL_W/2},
             TABLE_HALF_LEN*2 + RAIL_W*2, RAIL_H, RAIL_W, rail);
    DrawCube((Vector3){0, ry,  TABLE_HALF_WID + RAIL_W/2},
             TABLE_HALF_LEN*2 + RAIL_W*2, RAIL_H, RAIL_W, rail);
    DrawCube((Vector3){-TABLE_HALF_LEN - RAIL_W/2, ry, 0},
             RAIL_W, RAIL_H, TABLE_HALF_WID*2, rail);
    DrawCube((Vector3){ TABLE_HALF_LEN + RAIL_W/2, ry, 0},
             RAIL_W, RAIL_H, TABLE_HALF_WID*2, rail);
    // Top trim
    float trimY = TABLE_TOP + RAIL_H - 0.02f;
    DrawCube((Vector3){0, trimY, -TABLE_HALF_WID - RAIL_W/2},
             TABLE_HALF_LEN*2 + RAIL_W*2, 0.04f, RAIL_W*0.95f, railTop);
    DrawCube((Vector3){0, trimY,  TABLE_HALF_WID + RAIL_W/2},
             TABLE_HALF_LEN*2 + RAIL_W*2, 0.04f, RAIL_W*0.95f, railTop);
    DrawCube((Vector3){-TABLE_HALF_LEN - RAIL_W/2, trimY, 0},
             RAIL_W*0.95f, 0.04f, TABLE_HALF_WID*2, railTop);
    DrawCube((Vector3){ TABLE_HALF_LEN + RAIL_W/2, trimY, 0},
             RAIL_W*0.95f, 0.04f, TABLE_HALF_WID*2, railTop);

    // Pockets — corner pockets (0, 2, 3, 5) are drawn ~1.55x larger than the
    // side pockets so that the portion of the disc actually visible on the
    // felt (a quarter for corners vs a half for sides) ends up about the same
    // size. Side pockets (1, 4) stay at POCKET_R. The capture radius in
    // ball.c uses the same scaling so gameplay matches what the player sees.
    for (int p = 0; p < NUM_POCKETS; p++) {
        bool isCorner = (p == 0 || p == 2 || p == 3 || p == 5);
        float visR = isCorner ? POCKET_R * 1.55f : POCKET_R;
        // Recessed black cylinder for the pocket hole itself (cylinder top
        // sits just below the felt surface so its segmented walls don't poke
        // above). 32 segments for a smooth edge.
        DrawCylinder((Vector3){m->pockets[p].x, TABLE_TOP - 0.105f, m->pockets[p].z},
                     visR, visR, 0.20f, 32, (Color){5, 5, 5, 255});
        // NOTE: the brass ring used to live here. It was a DrawCircle3D
        // rendered as a thin polygonal ring and from the near-top-down
        // camera angle its segments stacked into a small striped square
        // beside each near-camera pocket. Removed - the pockets read fine
        // without it.
    }
    // Diamonds
    for (int i = -2; i <= 2; i++) {
        if (i == 0) continue;
        DrawSphere((Vector3){i * (TABLE_HALF_LEN/3.0f), trimY + 0.02f,
                              -TABLE_HALF_WID - RAIL_W*0.85f}, 0.08f, WHITE);
        DrawSphere((Vector3){i * (TABLE_HALF_LEN/3.0f), trimY + 0.02f,
                               TABLE_HALF_WID + RAIL_W*0.85f}, 0.08f, WHITE);
    }
}

void Render_DrawBalls(const Match* m) {
    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        Ball b = m->balls[i];
        // Soft shadow
        DrawCircle3D((Vector3){b.pos.x, TABLE_TOP + 0.005f, b.pos.z},
                     BALL_R * 0.95f, (Vector3){1,0,0}, 90, (Color){0,0,0,90});
        // Sphere
        DrawSphere(b.pos, BALL_R, b.color);
        DrawSphereWires(b.pos, BALL_R, 6, 6, (Color){0,0,0,40});
        // Stripe band for stripes (9-15)
        if (b.number >= 9 && b.number <= 15) {
            DrawCylinder((Vector3){b.pos.x, b.pos.y - BALL_R*0.35f, b.pos.z},
                         BALL_R*1.005f, BALL_R*1.005f, BALL_R*0.7f, 20,
                         (Color){250, 250, 245, 255});
        }
    }
}

void Render_DrawCueStick(const Match* m) {
    if (m->shot != SHOT_AIM || m->phase == PHASE_DONE) return;
    Ball cue = m->balls[0];
    if (cue.pocketed) return;

    float pullback = 1.2f + m->power * 1.8f;
    float length   = 6.5f;
    // Lift the stick noticeably above the rails so it visually clears them
    float stickY = cue.pos.y + 0.15f;
    Vector3 tip   = { cue.pos.x - cosf(m->aimAngle) * pullback,
                      stickY,
                      cue.pos.z - sinf(m->aimAngle) * pullback };
    Vector3 butt  = { cue.pos.x - cosf(m->aimAngle) * (pullback + length),
                      stickY + 0.3f,
                      cue.pos.z - sinf(m->aimAngle) * (pullback + length) };
    Vector3 tipFront = { cue.pos.x - cosf(m->aimAngle) * (pullback - 0.15f),
                         stickY,
                         cue.pos.z - sinf(m->aimAngle) * (pullback - 0.15f) };

    // Force the cue stick on top of everything else in the 3D scene so the
    // rails / corner pockets can't clip it at certain aim angles.
    rlDrawRenderBatchActive();
    rlDisableDepthTest();

    DrawCylinderEx(butt, tip,      0.08f, 0.04f, 8, (Color){180, 140, 90, 255});
    DrawCylinderEx(tip,  tipFront, 0.04f, 0.04f, 6, (Color){90,  60,  40, 255});

    rlDrawRenderBatchActive();
    rlEnableDepthTest();
}