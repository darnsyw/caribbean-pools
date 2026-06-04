# Caribbean Pools Pro — 3D Pool Tournament Edition

A multi-mode 3D pool game in C with raylib. Modular source across 8 paired
.c/.h files plus a shared `common.h`.

**Team:**

| Student ID  | Name        |
|-------------|-------------|
| 414855857   | 喬治約書亞  |
| 414855071   | 巫宥廷      |
| 414855865   | 范玉龍      |
| 414855808   | 都克雷      |
| 414855345   | 黃寶珍      |

---

## Build & Run — MSYS2 MinGW64 UCRT (grading target)

1. Install the toolchain and raylib once in the UCRT shell:

   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc \
             mingw-w64-ucrt-x86_64-make \
             mingw-w64-ucrt-x86_64-raylib
   ```

2. From the project root:

   ```bash
   make        # builds pool_game.exe
   make run    # builds and launches
   make clean  # removes the binary
   make info   # prints resolved compiler flags (debug aid)
   ```

The `Makefile` auto-detects the build environment. It uses
`pkg-config raylib` when available (the MSYS2 UCRT package provides it). If
`pkg-config` doesn't know about raylib, the Makefile falls back to a local
folder layout — drop `raylib.h` into `./Include/include/` and
`libraylib.a` into `./lib/lib/` and `make` will still work.

The same Makefile also builds on Linux (`apt install libraylib-dev`) and
macOS (`brew install raylib`) — `uname -s` is checked and the right system
libraries (`-lGL -lX11` / Cocoa frameworks) are linked automatically.

A `build.bat` is included as an alternative for Windows users who prefer
running `gcc` directly outside MSYS2.

---

## Deliverables in this zip

```
pool_game_project/
├── Makefile               (MSYS2 MinGW UCRT primary; Linux/macOS supported)
├── build.bat              (alternate Windows direct-gcc build)
├── README.md              (this file)
├── players_manual.pdf     (game description + how to play)
├── reflections.pdf        (2-page development reflections)
└── src/
    ├── common.h           shared types and tuning constants
    ├── main.c             entry point, screen state machine, input routing
    ├── game.c / game.h    match state, turn resolution, rules per mode
    ├── ball.c / ball.h    physics, rack setups, ball collisions
    ├── ai.c / ai.h        AI shot selection and animation
    ├── tournament.c / .h  bracket logic, AI auto-resolution
    ├── ui.c / ui.h        buttons, panels, scoreboard, animations
    ├── audio.c / audio.h  sound effects + commentary system
    └── render.c / render.h 3D scene drawing (room, table, balls, cue)
```

---

## Game overview (quick version — see players_manual.pdf for full detail)

- **Three modes:** 8-Ball, 9-Ball, Practice
- **AI opponent:** Easy / Medium / Hard
- **Tournament:** 8-player single-elimination bracket
- **Input:** keyboard primary (A/D aim, SPACE charge/shoot, WASD ball-in-hand)
  plus right-click-drag for fine mouse aim
- **F11** toggles fullscreen, **ESC** returns to menu

### Optional sound effects

Drop any of these 16-bit PCM `.wav` files into a `sounds/` folder next to
`pool_game.exe`:

```
break.wav  hit.wav  cushion.wav  pocket.wav
foul.wav   win.wav  cheer.wav    boo.wav
```

Missing files are silently skipped — the game runs without audio.

---

## Tuning

Constants live at the top of `src/common.h`:

- `FRICTION` — felt drag per frame (lower = stickier)
- `CUSHION_DAMP` — bounce energy retained off rails
- `MAX_POWER` — maximum shot velocity
- `BALL_R` — ball radius in world units
- `TABLE_HALF_LEN`, `TABLE_HALF_WID` — table dimensions

---

## Design notes

- All UI is drawn from raylib primitives — no external image, font, or model
  assets. The Caribbean menu background, ball icons, palm trees, and confetti
  win screen are all `DrawCircle` / `DrawTriangle` / `DrawRectangleGradient`.
- Ball physics: simple equal-mass elastic exchange along the collision normal,
  per-frame friction multiplier, cushion damping coefficient. No spin/swerve
  (real pool spin is much more involved than was practical for this project).
- AI uses pure geometry: for each legal target ball, project a line through to
  each pocket, check for blockers, pick the shortest unblocked path. Aim error
  scales with difficulty. The AI does not consider position after the shot.
- Save/load is not implemented. Tournament progress lives in memory only.
