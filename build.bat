@echo off
gcc -O2 -Wno-unused-variable -Isrc ^
    src\main.c src\audio.c src\ball.c src\game.c src\ai.c src\tournament.c src\ui.c src\render.c ^
    -o pool_game.exe ^
    -I"Include\include" -L"lib\lib" ^
    -lraylib -lopengl32 -lgdi32 -lwinmm -lm

if %errorlevel%==0 (
    echo Build OK. Launching...
    pool_game.exe
) else (
    echo Build FAILED.
    pause
)