#include "game.h"
#include "ball.h"
#include "audio.h"

void Game_InitPockets(Match* m) {
    m->pockets[0] = (Vector3){-TABLE_HALF_LEN, TABLE_TOP, -TABLE_HALF_WID};
    m->pockets[1] = (Vector3){              0, TABLE_TOP, -TABLE_HALF_WID};
    m->pockets[2] = (Vector3){ TABLE_HALF_LEN, TABLE_TOP, -TABLE_HALF_WID};
    m->pockets[3] = (Vector3){-TABLE_HALF_LEN, TABLE_TOP,  TABLE_HALF_WID};
    m->pockets[4] = (Vector3){              0, TABLE_TOP,  TABLE_HALF_WID};
    m->pockets[5] = (Vector3){ TABLE_HALF_LEN, TABLE_TOP,  TABLE_HALF_WID};
}

void Game_NewMatch(Match* m, GameMode mode,
                   const char* p1Name, bool p1AI, AIDifficulty p1Diff,
                   const char* p2Name, bool p2AI, AIDifficulty p2Diff) {
    memset(m, 0, sizeof(*m));
    Game_InitPockets(m);
    strncpy(m->players[0].name, p1Name, 23);
    strncpy(m->players[1].name, p2Name, 23);
    m->players[0].isAI = p1AI;
    m->players[1].isAI = p2AI;
    m->players[0].difficulty = p1Diff;
    m->players[1].difficulty = p2Diff;
    m->players[0].type = m->players[1].type = TYPE_NONE;
    if (mode == MODE_8BALL) {
        m->players[0].ballsRemaining = m->players[1].ballsRemaining = 7;
    } else {
        m->players[0].ballsRemaining = m->players[1].ballsRemaining = 9;
    }
    m->mode = mode;
    m->currentPlayer = 0;
    m->phase = PHASE_BREAK;
    m->shot  = SHOT_BIH;     // break starts in ball-in-hand (kitchen-restricted)
    m->aimAngle = 0;
    m->power = 0;
    m->charging = false;
    m->firstBallHit = -1;
    m->winnerIndex = -1;
    Ball_RackForMode(m, mode);
    Commentary_Push("Welcome to the table - %s vs %s!", p1Name, p2Name);
    Commentary_Push("%s to break.", p1Name);
}

int Game_CountRemainingByType(const Match* m, BallType t) {
    int c = 0;
    for (int i = 1; i < m->ballCount; i++) {
        if (i == 8) continue;
        if (!m->balls[i].pocketed && m->balls[i].type == t) c++;
    }
    return c;
}

void Game_FireCueBall(Match* m, float angle, float power) {
    m->balls[0].vel.x = cosf(angle) * power;
    m->balls[0].vel.z = sinf(angle) * power;
    m->pocketCountThisShot = 0;
    m->cuePocketedThisShot = false;
    m->eightPocketedThisShot = false;
    m->lowestSunkThisShot = false;
    m->firstBallHit = -1;
    if (m->phase == PHASE_BREAK) {
        Audio_PlayBreak();
        Commentary_Push("%s", Commentary_RandomBreak());
        m->phase = (m->mode == MODE_8BALL) ? PHASE_OPEN : PHASE_PLAY;
    }
    m->shot = SHOT_FIRE;
}

static void EndOfShot8Ball(Match* m) {
    Player* me  = &m->players[m->currentPlayer];
    Player* opp = &m->players[1 - m->currentPlayer];
    bool foul = m->cuePocketedThisShot;
    const char* foulReason = "Scratch!";

    // Foul: cue ball didn't touch any ball at all (excluding break)
    if (!foul && m->phase != PHASE_BREAK && m->firstBallHit < 0) {
        foul = true;
        foulReason = "No contact!";
    }

    // Foul: wrong-ball-first contact (only checked once each player has a type)
    if (!foul && me->type != TYPE_NONE && m->firstBallHit > 0) {
        BallType firstHitType = m->balls[m->firstBallHit].type;
        bool needsEight = (me->ballsRemaining == 0);
        bool legalFirst;
        if (needsEight) {
            legalFirst = (m->firstBallHit == 8);
        } else {
            legalFirst = (firstHitType == me->type);
        }
        if (!legalFirst) {
            foul = true;
            foulReason = "Wrong ball first!";
        }
    }

    // Type assignment in OPEN phase (after the break)
    if (m->phase == PHASE_OPEN && !foul && m->pocketCountThisShot > 0
        && !m->eightPocketedThisShot) {
        for (int k = 0; k < m->pocketCountThisShot; k++) {
            int n = m->pocketedThisShot[k];
            if (n == 0 || n == 8) continue;
            BallType t = m->balls[n].type;
            me->type  = t;
            opp->type = (t == TYPE_SOLID) ? TYPE_STRIPE : TYPE_SOLID;
            m->phase = PHASE_PLAY;
            Commentary_Push("%s takes %s.", me->name,
                  t == TYPE_SOLID ? "SOLIDS" : "STRIPES");
            break;
        }
    }

    me->ballsRemaining  = Game_CountRemainingByType(m, me->type);
    opp->ballsRemaining = Game_CountRemainingByType(m, opp->type);

    if (m->eightPocketedThisShot) {
        bool clearedOwn = (me->type != TYPE_NONE) && (me->ballsRemaining == 0);
        if (clearedOwn && !foul) {
            Commentary_Push("%s POCKETS THE EIGHT - GAME!", me->name);
            Audio_PlayCheer();
            Audio_PlayWin();
            m->winnerIndex = m->currentPlayer;
        } else {
            Commentary_Push("Eight ball goes down too soon. %s loses!", me->name);
            Audio_PlayBoo();
            Audio_PlayFoul();
            m->winnerIndex = 1 - m->currentPlayer;
        }
        m->phase = PHASE_DONE;
        return;
    }

    if (foul) {
        me->fouls++;
        Commentary_Push("%s Ball-in-hand for %s.", foulReason, opp->name);
        Audio_PlayBoo();
        Audio_PlayFoul();
        // If the cue ball was pocketed, restore it
        if (m->cuePocketedThisShot) {
            m->balls[0].pocketed = false;
        }
        Ball_PlaceCueAtHeadSpot(m);
        m->currentPlayer = 1 - m->currentPlayer;
        m->shot = SHOT_BIH;
        return;
    }

    bool sankOwn = false, sankOpp = false;
    for (int k = 0; k < m->pocketCountThisShot; k++) {
        int n = m->pocketedThisShot[k];
        if (n == 0 || n == 8) continue;
        if (me->type != TYPE_NONE) {
            if (m->balls[n].type == me->type) sankOwn = true;
            else                              sankOpp = true;
        } else {
            sankOwn = true;
        }
    }

    if (sankOwn && !sankOpp) {
        Commentary_Push("%s - %s", me->name, Commentary_RandomGoodPocket());
        Audio_PlayCheer();
    } else if (sankOpp && !sankOwn) {
        Commentary_Push("%s", Commentary_RandomBadPocket());
        Audio_PlayBoo();
        m->currentPlayer = 1 - m->currentPlayer;
    } else if (m->pocketCountThisShot == 0) {
        Commentary_Push("%s", Commentary_RandomMiss());
        m->currentPlayer = 1 - m->currentPlayer;
    } else {
        m->currentPlayer = 1 - m->currentPlayer;
        Commentary_Push("Mixed result - turn passes to %s.",
                        m->players[m->currentPlayer].name);
    }
    m->shot = SHOT_AIM;
}

static void EndOfShot9Ball(Match* m) {
    Player* me  = &m->players[m->currentPlayer];
    Player* opp = &m->players[1 - m->currentPlayer];
    bool foul = m->cuePocketedThisShot;

    int lowest = m->targetBallNumber;
    bool legalContact = (m->firstBallHit == lowest);
    if (!legalContact && m->pocketCountThisShot > 0) {
        // sinking the lowest gives an automatic legal contact
        for (int k = 0; k < m->pocketCountThisShot; k++) {
            if (m->pocketedThisShot[k] == lowest) { legalContact = true; break; }
        }
    }
    if (!foul && !legalContact) foul = true; // simplified: any non-lowest first hit = foul

    bool nineSunk = false;
    for (int k = 0; k < m->pocketCountThisShot; k++) {
        if (m->pocketedThisShot[k] == 9) { nineSunk = true; break; }
    }

    // Sink-the-9 wins (must also be a legal hit)
    if (nineSunk && !foul) {
        Commentary_Push("%s SINKS THE NINE - GAME!", me->name);
        Audio_PlayCheer();
        Audio_PlayWin();
        m->winnerIndex = m->currentPlayer;
        m->phase = PHASE_DONE;
        return;
    }
    if (nineSunk && foul) {
        // 9 sunk on a foul: respot the 9, give ball-in-hand
        m->balls[9].pocketed = false;
        m->balls[9].pos = (Vector3){TABLE_HALF_LEN * 0.5f, TABLE_TOP + BALL_R, 0};
        Commentary_Push("Nine sunk on a foul - it's respotted.");
    }

    // Standard count tracking (both players' "remaining" mirror balls left)
    int remaining = 0;
    for (int n = 1; n < m->ballCount; n++) if (!m->balls[n].pocketed) remaining++;
    me->ballsRemaining = opp->ballsRemaining = remaining;

    if (foul) {
        me->fouls++;
        Commentary_Push("Foul! Ball-in-hand for %s.", opp->name);
        Audio_PlayBoo();
        Audio_PlayFoul();
        if (m->cuePocketedThisShot) m->balls[0].pocketed = false;
        Ball_PlaceCueAtHeadSpot(m);
        m->currentPlayer = 1 - m->currentPlayer;
        m->shot = SHOT_BIH;
        m->targetBallNumber = Ball_LowestOnTable(m);
        return;
    }

    // Continue if the player legally pocketed any ball
    bool sankAny = (m->pocketCountThisShot > 0) && !m->cuePocketedThisShot;
    if (sankAny) {
        Commentary_Push("%s - %s", me->name, Commentary_RandomGoodPocket());
        Audio_PlayCheer();
    } else {
        Commentary_Push("%s", Commentary_RandomMiss());
        m->currentPlayer = 1 - m->currentPlayer;
    }
    m->targetBallNumber = Ball_LowestOnTable(m);
    m->shot = SHOT_AIM;
}

void Game_EndOfShot(Match* m) {
    if (m->mode == MODE_9BALL) EndOfShot9Ball(m);
    else                       EndOfShot8Ball(m);
}