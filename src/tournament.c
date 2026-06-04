#include "tournament.h"

static const char* aiNames[] = {
    "Hustler",  "Sharkbait", "Scratch", "Cueball",
    "Bankshot", "Diamond",   "Felix",   "Snake",
    "Ace",      "Chalkdust", "Rocket",  "Pocket",
};

void Tournament_Init(Tournament* t, const char* humanName, AIDifficulty diff) {
    memset(t, 0, sizeof(*t));
    t->round = 0;
    t->champion = -1;

    // Build the 8 starting names: human + 7 AI
    char names[8][24];
    bool isAI[8];
    AIDifficulty diffs[8];
    strncpy(names[0], humanName, 23); names[0][23] = 0;
    isAI[0] = false; diffs[0] = AI_NONE;
    int aiPool = sizeof(aiNames) / sizeof(aiNames[0]);
    int picks[12]; for (int i = 0; i < aiPool; i++) picks[i] = i;
    // Fisher-Yates shuffle
    for (int i = aiPool - 1; i > 0; i--) {
        int j = GetRandomValue(0, i);
        int tmp = picks[i]; picks[i] = picks[j]; picks[j] = tmp;
    }
    for (int i = 1; i < 8; i++) {
        strncpy(names[i], aiNames[picks[i-1]], 23);
        names[i][23] = 0;
        isAI[i] = true;
        // Mix difficulties: at least one of each
        if (i <= 2)      diffs[i] = AI_EASY;
        else if (i <= 5) diffs[i] = AI_MEDIUM;
        else             diffs[i] = AI_HARD;
        // Boss in the final tier matches the user's chosen difficulty
        if (i == 7) diffs[i] = diff;
    }

    // Quarterfinals: matches 0-3
    for (int i = 0; i < 4; i++) {
        BracketMatch* bm = &t->matches[i];
        strncpy(bm->p1Name, names[i*2], 23);
        strncpy(bm->p2Name, names[i*2+1], 23);
        bm->p1IsAI = isAI[i*2];
        bm->p2IsAI = isAI[i*2+1];
        bm->p1Diff = diffs[i*2];
        bm->p2Diff = diffs[i*2+1];
        bm->winnerIdx = -1;
        bm->needsHumanPlay = (!bm->p1IsAI || !bm->p2IsAI);
    }
    // Semis and final: empty
    for (int i = 4; i < 7; i++) {
        t->matches[i].winnerIdx = -1;
        t->matches[i].needsHumanPlay = false;
    }
}

const char* Tournament_RoundName(int round) {
    switch (round) {
        case 0: return "QUARTERFINALS";
        case 1: return "SEMIFINALS";
        case 2: return "FINAL";
        case 3: return "CHAMPION";
    }
    return "";
}

static int RoundStart(int round) {
    if (round == 0) return 0;
    if (round == 1) return 4;
    if (round == 2) return 6;
    return 7;
}
static int RoundCount(int round) {
    if (round == 0) return 4;
    if (round == 1) return 2;
    if (round == 2) return 1;
    return 0;
}

int Tournament_NextHumanMatch(const Tournament* t) {
    int start = RoundStart(t->round);
    int count = RoundCount(t->round);
    for (int i = start; i < start + count; i++) {
        if (t->matches[i].winnerIdx >= 0) continue;
        if (t->matches[i].needsHumanPlay) return i;
    }
    return -1;
}

static void FillNextRoundIfReady(Tournament* t) {
    int start = RoundStart(t->round);
    int count = RoundCount(t->round);
    for (int i = start; i < start + count; i++) {
        if (t->matches[i].winnerIdx < 0) return;
    }
    // All current-round matches done — advance
    if (t->round >= 2) { t->round = 3; return; }
    int nextStart = RoundStart(t->round + 1);
    for (int i = 0; i < count / 2; i++) {
        BracketMatch* a = &t->matches[start + i*2];
        BracketMatch* b = &t->matches[start + i*2 + 1];
        BracketMatch* nm = &t->matches[nextStart + i];
        const char* nA = (a->winnerIdx == 0) ? a->p1Name : a->p2Name;
        const char* nB = (b->winnerIdx == 0) ? b->p1Name : b->p2Name;
        bool aiA = (a->winnerIdx == 0) ? a->p1IsAI : a->p2IsAI;
        bool aiB = (b->winnerIdx == 0) ? b->p1IsAI : b->p2IsAI;
        AIDifficulty dA = (a->winnerIdx == 0) ? a->p1Diff : a->p2Diff;
        AIDifficulty dB = (b->winnerIdx == 0) ? b->p1Diff : b->p2Diff;
        strncpy(nm->p1Name, nA, 23); nm->p1Name[23] = 0;
        strncpy(nm->p2Name, nB, 23); nm->p2Name[23] = 0;
        nm->p1IsAI = aiA; nm->p2IsAI = aiB;
        nm->p1Diff = dA; nm->p2Diff = dB;
        nm->winnerIdx = -1;
        nm->needsHumanPlay = (!aiA || !aiB);
    }
    t->round++;
    if (t->round == 3) {
        // Champion is the winner of the final
        BracketMatch* fin = &t->matches[6];
        // The champion name lives in the final's winner slot
        (void)fin;
        t->champion = 1; // sentinel: > -1 means done
    }
}

void Tournament_AdvanceWinner(Tournament* t, int matchIdx, int winnerIdx) {
    if (matchIdx < 0 || matchIdx >= 7) return;
    t->matches[matchIdx].winnerIdx = winnerIdx;
    FillNextRoundIfReady(t);
}

void Tournament_AutoResolveAIMatches(Tournament* t) {
    bool didAny = true;
    int safety = 0;
    while (didAny && safety++ < 20) {
        didAny = false;
        int start = RoundStart(t->round);
        int count = RoundCount(t->round);
        for (int i = start; i < start + count; i++) {
            BracketMatch* bm = &t->matches[i];
            if (bm->winnerIdx >= 0) continue;
            if (bm->p1IsAI && bm->p2IsAI) {
                // Higher difficulty wins more often
                int s1 = (bm->p1Diff == AI_HARD) ? 70 : (bm->p1Diff == AI_MEDIUM) ? 50 : 30;
                int s2 = (bm->p2Diff == AI_HARD) ? 70 : (bm->p2Diff == AI_MEDIUM) ? 50 : 30;
                int total = s1 + s2 + 10;
                int roll = GetRandomValue(0, total);
                bm->winnerIdx = (roll < s1) ? 0 : 1;
                bm->p1Score = (bm->winnerIdx == 0) ? 5 : GetRandomValue(0, 4);
                bm->p2Score = (bm->winnerIdx == 1) ? 5 : GetRandomValue(0, 4);
                didAny = true;
            }
        }
        if (didAny) FillNextRoundIfReady(t);
    }
}

bool Tournament_IsComplete(const Tournament* t) {
    return t->round >= 3;
}
