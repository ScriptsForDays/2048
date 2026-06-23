# 2048 Game

A native Windows implementation of the classic 2048 puzzle game, written in C++ with the Win32 API.

## Preview

### Start menu

The focused launch screen lets players begin immediately or open the controls guide.

![2048 Game start menu](assets/Menu.png)

### Gameplay

The full-window 4 × 4 board presents the current score, tile grid, and in-game controls shortcut.

![2048 Game board](assets/Game.png)

### Controls guide

Players can review movement, merge, and restart instructions without losing their active game.

![2048 Game controls guide](assets/Controls.png)

## Play

Run `2048.exe` on Windows 10 or Windows 11. It is packaged as a standalone executable and does not require MSYS2, MinGW, or extra game files.

- Select **Play Game** on the start screen.
- Use the arrow keys to slide all tiles.
- Tiles with the same number merge when they collide.
- Press `R` at any time to start a fresh game.
- Select the controls icon in the upper-right corner for the control guide.

## Screens

- **Start**: begin a new game or open the controls guide.
- **Game**: play on the 4 x 4 board and track your score.
- **Controls**: return to the current board or to the main menu.
- **Game over**: view your final score and restart with **Play Again** or `R`.

## Build from source

The project uses a single C++ source file and header:

```powershell
windres 2048.rc -O coff -o 2048-resource.o
g++ -std=c++17 -Wall -Wextra -pedantic -static -static-libgcc -static-libstdc++ 2048.cpp 2048-resource.o -o 2048.exe -mwindows
```

These commands embed the anti-aliased multi-size application icon into the standalone Windows executable.

## Project files

- `2048.cpp` - window setup, game rules, input handling, drawing, and application entry point.
- `2048.h` - `Window` class declaration and game state.
- `2048.rc` - embeds the title-bar and taskbar icon into the executable.
- `assets/Icon/2048.ico` - multi-size source icon used during the build.
- `2048.exe` - built game executable.
