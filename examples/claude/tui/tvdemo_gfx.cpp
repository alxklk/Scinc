// The Turbo Vision style desktop of tvdemo.cpp, drawn in a graphic window with
// the stroke font instead of in a terminal.
//
//   ./build_so.sh                  once, builds the file and clock library
//   Scinc tvdemo_gfx.cpp [file]    from this folder
//   Scinc -js tvdemo_gfx.cpp   writes tvdemo_gfx.cpp.html, to run in a browser
#define TV_GFX
#define G_SCREEN_SCALE 2
#include "tvdemo.cpp"
