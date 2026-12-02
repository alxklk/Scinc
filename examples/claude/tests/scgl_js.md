# scgl_js

The OpenGL functions of `../opengl/scgl.h`, checked as numbers. The VM uses
`scgl_dl.so` (desktop GL through SDL2) and the page uses `scgl_dl.js`
(WebGL 2). Both should print the same lines.

    cd examples/claude/tests
    Scinc scgl_js.cpp               # the VM (build ../opengl/scgl_dl.so first)
    Scinc -js scgl_js.cpp           # writes scgl_js.cpp.html

Each check draws into a 64x64 float framebuffer (`glwFloatTexture`,
`glwTextureFramebuffer`) and prints one pixel read back with
`glwReadPixelsF`. Floats keep the values exact, where the window's 8 bits
would round them.

| Check | What it shows |
|---|---|
| clear | `glClearColor`, `glClear` |
| flat quad, polygon, quad strip | `GL_FLAT` takes its colour from the vertex GL names: the last of a quad, the first of a polygon, the fourth of a quad strip's quad |
| directional, point and spot light | per-vertex lighting: diffuse, specular with shininess, attenuation, spot cutoff and exponent, drawn on a grid of triangles |
| colour material | `GL_COLOR_MATERIAL`; the material keeps the colour afterwards, as in GL |
| two-sided, back | `GL_LIGHT_MODEL_TWO_SIDE` with a back material, on a clockwise polygon |
| linear fog, exp fog | fog by eye distance |
| texture modulate, replace | a 2x2 `glwTexImage2D` texture (`0xAARRGGBB`), `GL_NEAREST`, `glTexEnvi` |
| list, colour of the caller | a display list whose `glBegin`..`glEnd` sets no colour takes the colour current when the list runs |
| list, its own colour | a colour the list sets stays current after the list |
| wide line | `glLineWidth(5)`: 2 pixels off the line are drawn, 4 are not |
| vertex arrays | `glwVertexArray`, `glwColorArray`, `glDrawElements` with `GL_QUADS` |
| GLSL 1.20 shader | the shader is not valid GLSL ES 3.00 as written: `p / 64`, `float s = 0`, `pow(k, 2)`, int index and loop, and a uniform named `texture` |

The last line is `glGetError 0`.

Under Node there is no window. The program prints `no OpenGL window` and
stops.

## Checked

The VM (Mesa llvmpipe under Xvfb) and the page (Chrome, WebGL 2 on
SwiftShader) print the same 25 lines.

The other OpenGL programs in `../opengl` were compared with the VM side by
side as screenshots. See the opengl section of `../README.md`.
