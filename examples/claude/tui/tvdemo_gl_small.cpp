// tvdemo_gl.cpp with the interpreter's 6x12 font: 150x42 cells at the same size.
//
//   Scinc tvdemo_gl_small.cpp [file]     from this folder (see tvdemo_gl.cpp)
//   Scinc -js tvdemo_gl_small.cpp   writes tvdemo_gl_small.cpp.html, to run in a browser
#define TV_GFX
#define TV_GL
#define TV_GL_SMALL
#define TV_GL_SCALE 2
#define TV_GL_TITLE "tvdemo (OpenGL, 6x12)"
#include "tvdemo.cpp"
