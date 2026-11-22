// sudoku_tui.cpp drawn in a graphic window with the stroke font instead of in a
// terminal: the same desktop, game and save file.
//
//   ../../claude/tui/build_so.sh    once, builds the terminal library
//   Scinc sudoku_tui_gfx.cpp        from this folder; Ctrl+= and Ctrl+- zoom
#define TV_GFX
#define TV_GFX_COLS 100
#define TV_GFX_ROWS 35
#define G_SCREEN_SCALE 2
#include "sudoku_tui.cpp"
