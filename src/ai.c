#include "ai.h"
#include "game.h"
#include "ball.h"

// =====================================================================
//  Pool AI
//
//  Strategy is intentionally simple but reliable:
//   1. Pick the legal target ball (lowest in 9-ball, own type in 8-ball).
//   2. Try every pocket; score by total distance + line-of-sight checks.
//   3. If anything is unreachable, fall back to the simplest direct shot.
//   4. Apply a small random aim/power error scaled by difficulty.
// =====================================================================

static int PickTargetBall(const Match* m) {
    Player me = m->players[m->currentPlayer];
    if (m->mode == MODE_9BALL) {
        int low = Ball_LowestOnTable(m);
        return (low > 0) ? low : -1;
    }
    if (me.type == TYPE_NONE) {
        // Open table - pick the closest non-8 non-cue ball
        Vector3 cue = m->balls[0].pos;
        int best = -1; float bestD = 1e9f;
        for (int i = 1; i < m->ballCount; i++) {
            if (i == 8) continue;
            if (m->balls[i].pocketed) continue;
            float dx = m->balls[i].pos.x - cue.x;
            float dz = m->balls[i].pos.z - cue.z;
            float d = dx*dx + dz*dz;
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }
    if (me.ballsRemaining == 0) {
        return m->balls[8].pocketed ? -1 : 8;
    }
    Vector3 cue = m->balls[0].pos;
    int best = -1; float bestD = 1e9f;
    for (int i = 1; i < m->ballCount; i++) {
        if (i == 8) continue;
        if (m->balls[i].pocketed) continue;
        if (m->balls[i].type != me.type) continue;
        float dx = m->balls[i].pos.x - cue.x;
        float dz = m->balls[i].pos.z - cue.z;
        float d = dx*dx + dz*dz;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

static float Dist2(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return dx*dx + dz*dz;
}

static bool LineBlocked(const Match* m, Vector3 from, Vector3 target,
                        int excludeA, int excludeB) {
    float dx = target.x - from.x, dz = target.z - from.z;
    float len = sqrtf(dx*dx + dz*dz);
    if (len < 0.01f) return false;
    float nx = dx/len, nz = dz/len;
    for (int i = 0; i < m->ballCount; i++) {
        if (i == excludeA || i == excludeB) continue;
        if (m->balls[i].pocketed) continue;
        float bx = m->balls[i].pos.x - from.x;
        float bz = m->balls[i].pos.z - from.z;
        float proj = bx*nx + bz*nz;
        if (proj < 0 || proj > len) continue;
        float perpx = bx - proj*nx;
        float perpz = bz - proj*nz;
        float perp2 = perpx*perpx + perpz*perpz;
        float r = BALL_R * 1.7f;
        if (perp2 < r*r) return true;
    }
    return false;
}

static float ComputeAimAngle(Vector3 cue, Vector3 target, Vector3 pocket) {
    float dx = pocket.x - target.x, dz = pocket.z - target.z;
    float len = sqrtf(dx*dx + dz*dz);
    if (len < 0.01f) return atan2f(target.z - cue.z, target.x - cue.x);
    float ux = dx/len, uz = dz/len;
    float gx = target.x - ux * (BALL_R * 2.0f);
    float gz = target.z - uz * (BALL_R * 2.0f);
    return atan2f(gz - cue.z, gx - cue.x);
}

void AI_PlanShot(Match* m) {
    Player me = m->players[m->currentPlayer];
    Vector3 cue = m->balls[0].pos;

    int target = PickTargetBall(m);
    if (target < 0) {
        m->aiTargetAim = (float)GetRandomValue(0, 360) * DEG2RAD;
        m->aiTargetPower = MAX_POWER * 0.7f;
        m->aiPhase = 0;
        m->aiThinkTimer = 0.4f;
        m->aiActionTimer = 0;
        return;
    }
    Vector3 tpos = m->balls[target].pos;

    int bestPocket = -1;
    float bestScore = 1e9f;
    for (int p = 0; p < NUM_POCKETS; p++) {
        Vector3 pp = m->pockets[p];

        Vector3 dirCueToTarget = {tpos.x - cue.x, 0, tpos.z - cue.z};
        Vector3 dirTargetToPocket = {pp.x - tpos.x, 0, pp.z - tpos.z};
        float dotProd = dirCueToTarget.x * dirTargetToPocket.x +
                        dirCueToTarget.z * dirTargetToPocket.z;
        if (dotProd <= 0) continue;

        bool blockedToTarget = LineBlocked(m, cue, tpos, 0, target);
        bool blockedToPocket = LineBlocked(m, tpos, pp, 0, target);
        if (blockedToTarget || blockedToPocket) continue;

        float distCueToTarget   = sqrtf(Dist2(cue, tpos));
        float distTargetToPocket = sqrtf(Dist2(tpos, pp));
        float score = distCueToTarget + distTargetToPocket * 0.7f;
        if (score < bestScore) { bestScore = score; bestPocket = p; }
    }

    float aim, pwr;
    if (bestPocket < 0) {
        aim = atan2f(tpos.z - cue.z, tpos.x - cue.x);
        pwr = MAX_POWER * 0.75f;
    } else {
        aim = ComputeAimAngle(cue, tpos, m->pockets[bestPocket]);
        float distTotal = sqrtf(Dist2(cue, tpos)) +
                          sqrtf(Dist2(tpos, m->pockets[bestPocket]));
        pwr = Clamp(distTotal * 0.05f + 0.7f, 0.85f, MAX_POWER * 0.92f);
    }

    float aimError, powerError;
    switch (me.difficulty) {
        case AI_EASY:   aimError = 12.0f * DEG2RAD; powerError = 0.55f; break;
        case AI_MEDIUM: aimError =  4.5f * DEG2RAD; powerError = 0.20f; break;
        case AI_HARD:   aimError =  1.2f * DEG2RAD; powerError = 0.06f; break;
        default:        aimError =  6.0f * DEG2RAD; powerError = 0.30f; break;
    }
    aim += ((float)GetRandomValue(-100, 100) / 100.0f) * aimError;
    pwr += ((float)GetRandomValue(-100, 100) / 100.0f) * powerError;
    pwr = Clamp(pwr, 0.7f, MAX_POWER);

    m->aiTargetAim = aim;
    m->aiTargetPower = pwr;
    m->aiPhase = 0;
    m->aiThinkTimer = 0.6f + (float)GetRandomValue(0, 40) / 100.0f;
    m->aiActionTimer = 0;
}

bool AI_Update(Match* m, float dt) {
    // Safety timeout: if any phase takes too long, force-fire to recover.
    m->aiActionTimer += dt;
    if (m->aiActionTimer > 6.0f) {
        m->aiActionTimer = 0;
        m->aiPhase = 0;
        m->charging = false;
        // Set a guaranteed-working shot so we don't fire with zero power
        if (m->power < 0.8f) m->power = 1.2f;
        return true;
    }

    switch (m->aiPhase) {
        case 0: {  // think
            m->aiThinkTimer -= dt;
            if (m->aiThinkTimer <= 0) {
                m->aiPhase = 1;
                m->aiActionTimer = 0;
            }
            return false;
        }
        case 1: {  // aim — fast, decisive rotation
            float diff = m->aiTargetAim - m->aimAngle;
            while (diff >  PI) diff -= 2 * PI;
            while (diff < -PI) diff += 2 * PI;
            float step = 6.0f * dt;  // 6 rad/s — finishes in <0.6s worst case
            if (fabsf(diff) <= step) {
                m->aimAngle = m->aiTargetAim;
                m->aiPhase = 2;
                m->charging = true;
                m->aiActionTimer = 0;
            } else {
                m->aimAngle += (diff > 0 ? step : -step);
            }
            return false;
        }
        case 2: {  // charge — fast so AI doesn't dawdle
            float chargeRate = POWER_CHARGE_SPD * 1.6f;
            m->power += chargeRate * dt;
            if (m->power >= m->aiTargetPower) {
                m->power = m->aiTargetPower;
                m->aiPhase = 3;
            }
            return false;
        }
        case 3: {  // release
            m->charging = false;
            return true;
        }
    }
    return false;
}
