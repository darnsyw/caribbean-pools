#include "ball.h"
#include "audio.h"

Color Ball_ColorFor(int n) {
    switch (n) {
        case 0:  return (Color){250, 248, 240, 255};
        case 1:  case 9:  return (Color){240, 200, 30, 255};
        case 2:  case 10: return (Color){25, 60, 180, 255};
        case 3:  case 11: return (Color){210, 35, 35, 255};
        case 4:  case 12: return (Color){95, 35, 135, 255};
        case 5:  case 13: return (Color){240, 115, 25, 255};
        case 6:  case 14: return (Color){25, 120, 65, 255};
        case 7:  case 15: return (Color){125, 55, 35, 255};
        case 8:  return (Color){15, 15, 15, 255};
    }
    return WHITE;
}

BallType Ball_TypeFor(int n, GameMode mode) {
    if (mode == MODE_9BALL) {
        if (n == 0) return TYPE_CUE;
        return TYPE_NUMBER;
    }
    if (n == 0) return TYPE_CUE;
    if (n == 8) return TYPE_EIGHT;
    if (n >= 1 && n <= 7) return TYPE_SOLID;
    return TYPE_STRIPE;
}

static void RackBall(Match* m, int n, Vector3 pos) {
    m->balls[n].pos    = pos;
    m->balls[n].vel    = (Vector3){0, 0, 0};
    m->balls[n].number = n;
    m->balls[n].type   = Ball_TypeFor(n, m->mode);
    m->balls[n].pocketed = false;
    m->balls[n].pocketedBy = -1;     // unknown until something drops in a pocket
    m->balls[n].color  = Ball_ColorFor(n);
    m->balls[n].spinVisual = 0.0f;
}

void Ball_PlaceCueAtHeadSpot(Match* m) {
    m->balls[0].pos = (Vector3){-TABLE_HALF_LEN * 0.55f, TABLE_TOP + BALL_R, 0};
    m->balls[0].vel = (Vector3){0, 0, 0};
    m->balls[0].pocketed = false;
}

void Ball_RackForMode(Match* m, GameMode mode) {
    m->mode = mode;
    if (mode == MODE_9BALL) {
        m->ballCount = NUM_BALLS_9;
        int order[9] = {1, 2, 3, 4, 9, 5, 6, 7, 8};
        float spacing = BALL_R * 2.02f;
        float apexX   = TABLE_HALF_LEN * 0.5f;
        Vector3 slot[9];
        slot[0] = (Vector3){apexX,                                      TABLE_TOP+BALL_R, 0};
        slot[1] = (Vector3){apexX + spacing*cosf(30*DEG2RAD),           TABLE_TOP+BALL_R, -spacing*0.5f};
        slot[2] = (Vector3){apexX + spacing*cosf(30*DEG2RAD),           TABLE_TOP+BALL_R,  spacing*0.5f};
        slot[3] = (Vector3){apexX + 2*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R, -spacing};
        slot[4] = (Vector3){apexX + 2*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R,  0};
        slot[5] = (Vector3){apexX + 2*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R,  spacing};
        slot[6] = (Vector3){apexX + 3*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R, -spacing*0.5f};
        slot[7] = (Vector3){apexX + 3*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R,  spacing*0.5f};
        slot[8] = (Vector3){apexX + 4*spacing*cosf(30*DEG2RAD),         TABLE_TOP+BALL_R,  0};
        int mapping[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
        for (int i = 0; i < 9; i++) {
            int n = order[i];
            RackBall(m, n, slot[mapping[i]]);
        }
        RackBall(m, 0, (Vector3){-TABLE_HALF_LEN * 0.55f, TABLE_TOP + BALL_R, 0});
    } else {
        m->ballCount = NUM_BALLS_8;
        int rack[15] = {
            1,
            11, 2,
            3, 8, 14,
            12, 4, 10, 6,
            7, 13, 15, 5, 9
        };
        float spacing = BALL_R * 2.02f;
        float apexX = TABLE_HALF_LEN * 0.5f;
        int idx = 0;
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col <= row; col++) {
                int n = rack[idx++];
                float x = apexX + row * spacing * cosf(30 * DEG2RAD);
                float z = (col - row * 0.5f) * spacing;
                RackBall(m, n, (Vector3){x, TABLE_TOP + BALL_R, z});
            }
        }
        RackBall(m, 0, (Vector3){-TABLE_HALF_LEN * 0.55f, TABLE_TOP + BALL_R, 0});
    }
    m->targetBallNumber = (mode == MODE_9BALL) ? 1 : 0;
}

bool Ball_AllStopped(const Match* m) {
    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        if (fabsf(m->balls[i].vel.x) > MIN_VEL ||
            fabsf(m->balls[i].vel.z) > MIN_VEL) return false;
    }
    return true;
}

static void HandleCushions(Ball* b) {
    bool hit = false;
    float maxX =  TABLE_HALF_LEN - BALL_R;
    float minX = -TABLE_HALF_LEN + BALL_R;
    float maxZ =  TABLE_HALF_WID - BALL_R;
    float minZ = -TABLE_HALF_WID + BALL_R;
    if (b->pos.x > maxX) { b->pos.x = maxX; b->vel.x = -b->vel.x * CUSHION_DAMP; hit = true; }
    if (b->pos.x < minX) { b->pos.x = minX; b->vel.x = -b->vel.x * CUSHION_DAMP; hit = true; }
    if (b->pos.z > maxZ) { b->pos.z = maxZ; b->vel.z = -b->vel.z * CUSHION_DAMP; hit = true; }
    if (b->pos.z < minZ) { b->pos.z = minZ; b->vel.z = -b->vel.z * CUSHION_DAMP; hit = true; }
    if (hit) {
        float speed = sqrtf(b->vel.x*b->vel.x + b->vel.z*b->vel.z);
        if (speed > 0.05f) Audio_PlayCushion(speed);
    }
}

static void HandleBallCollisions(Match* m) {
    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        for (int j = i + 1; j < m->ballCount; j++) {
            if (m->balls[j].pocketed) continue;
            float dx = m->balls[j].pos.x - m->balls[i].pos.x;
            float dz = m->balls[j].pos.z - m->balls[i].pos.z;
            float dist2 = dx*dx + dz*dz;
            float minD = BALL_R * 2.0f;
            if (dist2 < minD * minD && dist2 > 0.000001f) {
                float dist = sqrtf(dist2);
                float nx = dx / dist, nz = dz / dist;
                float overlap = (minD - dist) * 0.5f;
                m->balls[i].pos.x -= nx * overlap; m->balls[i].pos.z -= nz * overlap;
                m->balls[j].pos.x += nx * overlap; m->balls[j].pos.z += nz * overlap;
                float vix = m->balls[i].vel.x, viz = m->balls[i].vel.z;
                float vjx = m->balls[j].vel.x, vjz = m->balls[j].vel.z;
                float vin = vix*nx + viz*nz;
                float vjn = vjx*nx + vjz*nz;
                if (vin - vjn < 0) continue;
                m->balls[i].vel.x += (vjn - vin) * nx;
                m->balls[i].vel.z += (vjn - vin) * nz;
                m->balls[j].vel.x += (vin - vjn) * nx;
                m->balls[j].vel.z += (vin - vjn) * nz;
                float impact = fabsf(vin - vjn);
                if (impact > 0.06f) Audio_PlayHit(impact);

                if (m->firstBallHit < 0) {
                    if (i == 0) m->firstBallHit = j;
                    else if (j == 0) m->firstBallHit = i;
                }
            }
        }
    }
}

static void HandlePockets(Match* m) {
    // Corner pockets (indices 0, 2, 3, 5) use a 1.55x larger capture radius
    // to match their bigger visual size in render.c, so the gameplay matches
    // what the player sees. Side pockets (1, 4) stay at the base POCKET_R.
    // Both add half a ball-radius so a ball drops in as soon as it has
    // substantially rolled over the dark pocket circle.
    float baseCapSide   = POCKET_R + BALL_R * 0.50f;
    float baseCapCorner = POCKET_R * 1.55f + BALL_R * 0.50f;
    float capSide2   = baseCapSide   * baseCapSide;
    float capCorner2 = baseCapCorner * baseCapCorner;

    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        for (int p = 0; p < NUM_POCKETS; p++) {
            bool isCorner = (p == 0 || p == 2 || p == 3 || p == 5);
            float cap2 = isCorner ? capCorner2 : capSide2;
            float dx = m->balls[i].pos.x - m->pockets[p].x;
            float dz = m->balls[i].pos.z - m->pockets[p].z;
            if (dx*dx + dz*dz < cap2) {
                m->balls[i].pocketed = true;
                // Credit the player who took the shot. This is what the 9-ball
                // tray uses to decide whose tray each ball appears under -
                // previously the tray split by ball NUMBER (1-4 vs 5-9), which
                // meant pocketing two balls on the break put one in each tray.
                // Now both balls correctly go to the breaker's tray.
                m->balls[i].pocketedBy = m->currentPlayer;
                m->balls[i].vel = (Vector3){0,0,0};
                if (m->pocketCountThisShot < NUM_BALLS_MAX)
                    m->pocketedThisShot[m->pocketCountThisShot++] = i;
                if (i == 0) m->cuePocketedThisShot = true;
                else if (i == 8) m->eightPocketedThisShot = true;
                Audio_PlayPocket();
                break;
            }
        }
    }
}

void Ball_StepPhysics(Match* m) {
    // Sub-stepping prevents tunneling at high velocity. At MAX_POWER (~2.6)
    // the cue moves ~4x its own diameter per frame, which lets it skip
    // through target balls without ever overlapping at any discrete tick.
    // We split each frame into N substeps so no ball moves more than half
    // a radius per substep - well under the diameter.
    float maxSpeed = 0.0f;
    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        float s = sqrtf(m->balls[i].vel.x * m->balls[i].vel.x +
                        m->balls[i].vel.z * m->balls[i].vel.z);
        if (s > maxSpeed) maxSpeed = s;
    }

    const float maxStepDist = BALL_R * 0.5f;
    int substeps = 1;
    if (maxSpeed > maxStepDist) {
        substeps = (int)ceilf(maxSpeed / maxStepDist);
        if (substeps > 24) substeps = 24;
    }
    float invSub = 1.0f / (float)substeps;

    for (int s = 0; s < substeps; s++) {
        for (int i = 0; i < m->ballCount; i++) {
            if (m->balls[i].pocketed) continue;
            m->balls[i].pos.x += m->balls[i].vel.x * invSub;
            m->balls[i].pos.z += m->balls[i].vel.z * invSub;
            HandleCushions(&m->balls[i]);
        }
        HandleBallCollisions(m);
        HandlePockets(m);
    }

    for (int i = 0; i < m->ballCount; i++) {
        if (m->balls[i].pocketed) continue;
        m->balls[i].vel.x *= FRICTION;
        m->balls[i].vel.z *= FRICTION;
        float speed = sqrtf(m->balls[i].vel.x * m->balls[i].vel.x +
                            m->balls[i].vel.z * m->balls[i].vel.z);
        if (speed < MIN_VEL) {
            m->balls[i].vel.x = 0;
            m->balls[i].vel.z = 0;
        }
        m->balls[i].spinVisual += speed * 6.0f;
    }
}

int Ball_LowestOnTable(const Match* m) {
    for (int n = 1; n < m->ballCount; n++) {
        if (!m->balls[n].pocketed) return n;
    }
    return -1;
}