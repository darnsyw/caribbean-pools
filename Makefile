# ============================================================
#  Billiards Hall / Caribbean Pools Pro — Makefile
#
#  Primary target environment: MSYS2 MinGW64 UCRT (Windows)
#  Also supports: Linux, macOS, MSYS2 MINGW64 (non-UCRT)
#
#  Build:   make
#  Run:     make run
#  Clean:   make clean
#
#  raylib resolution order:
#    1. If `pkg-config raylib` succeeds, use its flags.
#       (On MSYS2 UCRT install with:
#          pacman -S mingw-w64-ucrt-x86_64-raylib)
#    2. Otherwise fall back to local headers at ./Include/include
#       and ./lib/lib/libraylib.a (matches the build.bat layout).
# ============================================================

CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wno-unused-variable -std=c11 -Isrc
LDFLAGS ?=

# ---------- OS / shell detection ----------
# On MSYS2 / MinGW, $(OS) is set to "Windows_NT" by the underlying Windows
# environment. uname -s returns one of: MSYS_NT-*, MINGW64_NT-*, UCRT64_NT-*,
# CLANG64_NT-*, etc. We treat all of those as "Windows" for linking purposes.
UNAME_S := $(shell uname -s 2>/dev/null)

IS_WINDOWS := 0
ifeq ($(OS),Windows_NT)
    IS_WINDOWS := 1
endif
ifneq (,$(findstring MINGW,$(UNAME_S)))
    IS_WINDOWS := 1
endif
ifneq (,$(findstring MSYS,$(UNAME_S)))
    IS_WINDOWS := 1
endif
ifneq (,$(findstring UCRT,$(UNAME_S)))
    IS_WINDOWS := 1
endif
ifneq (,$(findstring CYGWIN,$(UNAME_S)))
    IS_WINDOWS := 1
endif

# ---------- raylib flags: try pkg-config first ----------
# We probe pkg-config and capture both cflags and libs in one shot.
# If pkg-config doesn't know about raylib, the variables stay empty and
# we fall back to the local ./Include and ./lib folders.
HAVE_PKGCONFIG := $(shell pkg-config --exists raylib 2>/dev/null && echo yes)

ifeq ($(HAVE_PKGCONFIG),yes)
    RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib)
    RAYLIB_LIBS   := $(shell pkg-config --libs raylib)
    RAYLIB_SOURCE := pkg-config
else
    # Local fallback (matches build.bat layout: ./Include/include + ./lib/lib)
    RAYLIB_CFLAGS := -IInclude/include
    RAYLIB_LIBS   := -Llib/lib -lraylib
    RAYLIB_SOURCE := local (./Include, ./lib)
endif

CFLAGS  += $(RAYLIB_CFLAGS)
LDFLAGS += $(RAYLIB_LIBS)

# ---------- Platform-specific link libs ----------
ifeq ($(IS_WINDOWS),1)
    # Windows / MSYS2 MinGW UCRT — raylib needs these Win32 system libs
    LDFLAGS += -lopengl32 -lgdi32 -lwinmm -lm
    TARGET  := pool_game.exe
    RUN     := ./pool_game.exe
else
    ifeq ($(UNAME_S),Linux)
        LDFLAGS += -lGL -lpthread -ldl -lrt -lX11 -lm
    endif
    ifeq ($(UNAME_S),Darwin)
        LDFLAGS += -framework OpenGL -framework Cocoa -framework IOKit \
                   -framework CoreAudio -framework CoreVideo
    endif
    # Fallback for other Unix-likes
    ifeq (,$(filter Linux Darwin,$(UNAME_S)))
        LDFLAGS += -lm
    endif
    TARGET  := pool_game
    RUN     := ./pool_game
endif

# ---------- Sources ----------
SRCS := src/main.c       \
        src/audio.c      \
        src/ball.c       \
        src/game.c       \
        src/ai.c         \
        src/tournament.c \
        src/ui.c         \
        src/render.c

HDRS := $(wildcard src/*.h)

# ---------- Targets ----------
.PHONY: all run clean info help

all: $(TARGET)

$(TARGET): $(SRCS) $(HDRS)
	@echo "==> Building $(TARGET)"
	@echo "    OS: $(UNAME_S)  (Windows=$(IS_WINDOWS))"
	@echo "    raylib source: $(RAYLIB_SOURCE)"
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)
	@echo "==> Build OK: $(TARGET)"

run: $(TARGET)
	@echo "==> Running $(TARGET)"
	$(RUN)

clean:
	@echo "==> Cleaning"
	-rm -f pool_game pool_game.exe

info:
	@echo "CC            = $(CC)"
	@echo "UNAME_S       = $(UNAME_S)"
	@echo "IS_WINDOWS    = $(IS_WINDOWS)"
	@echo "RAYLIB_SOURCE = $(RAYLIB_SOURCE)"
	@echo "CFLAGS        = $(CFLAGS)"
	@echo "LDFLAGS       = $(LDFLAGS)"
	@echo "TARGET        = $(TARGET)"
	@echo "SRCS          = $(SRCS)"

help:
	@echo "Targets:"
	@echo "  make        build $(TARGET)"
	@echo "  make run    build and run"
	@echo "  make clean  remove built binaries"
	@echo "  make info   print resolved build settings"
