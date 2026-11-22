// viscous_fingers.cpp - Saffman-Taylor viscous fingering screensaver.
//
// A thin, runny fluid is pushed into a thick one between two glass plates
// (a Hele-Shaw cell). The interface is unstable - Saffman and Taylor, 1958:
// wherever the runny fluid gets slightly ahead, the pressure gradient in
// front of it steepens, so it runs ahead faster still - and it breaks up
// into fingers that split at their tips and compete, the slower ones
// shielded by the faster ones.
//
// The cell is simulated on the GPU, in float textures:
//   - Darcy's law in the gap: velocity u = -k m(c) grad p, with the
//     mobility m = exp(lnM (c - 1)) from the concentration c of the
//     injected fluid (1 = injected, 0 = resident, viscosity ratio M), and
//     k a slightly uneven gap (permeability noise seeds the instability);
//   - incompressibility, div(k m grad p) = 0: the pressure is relaxed by
//     SOR on an isotropic 9-point stencil (four colours, so it is true
//     Gauss-Seidel) every step, warm started from the previous step;
//   - c is carried along u by semi-Lagrangian advection (RK2 back-trace,
//     Catmull-Rom sampling), with diffusion that sets the finger width.
//     The interface must stay a few cells wide: a sharper one, or plain
//     bilinear sampling, or the 5-point stencil, all made the fingers grow
//     along the grid axes into a cross;
//   - the time step follows the fastest front speed (a reduction pass,
//     read back each frame), so the pattern grows at a steady pace.
// Two geometries: the radial cell (injected through a hole in the middle,
// the classic branching flower, 768x768) and the linear channel (pushed in
// from the left, 960x200: the fingers compete, the leaders shield the rest,
// and a few wide fingers - towards the single Saffman-Taylor finger - run
// down the channel). Each pattern runs until the front reaches the far end,
// stays for a few seconds, fades, and a new one starts with random
// viscosity ratio, diffusion, gap noise and colours. The colour of the injected fluid records when it
// got there, so the growth history shows as bands.
//
//   ./build_so.sh           (once, builds scgl_dl.so)
//   Scinc viscous_fingers.cpp [w h]        (default 1100x860)
//   nvrun Scinc viscous_fingers.cpp        (on the NVIDIA GPU)
//
// Keys: N new pattern, M radial/channel, [ / ] viscosity ratio,
//       , / . finger width (diffusion), - / + speed, C colours,
//       space pause, F fullscreen, S save viscous_fingers.bmp, Esc/Q quit.

#include <stdio.h>
#include "scgl.h"
#include "../../algorithm/Token.h"
#include "../../algorithm/Lex.h"

typedef char* pchar;

#define BLOCK 8          // reduction block size (texels)
#define MAXRED 256       // max texels read back (second reduction level)

// ---------------------------------------------------------------- shaders
char* quadVS =
	"#version 120\n"
	"varying vec2 vUV;\n"
	"void main(){ vUV = gl_Vertex.xy * 0.5 + 0.5; gl_Position = gl_Vertex; }\n";

// Domain setup: D.r = cell type (1 fluid, 0 outlet p=0, 2 inlet p=1,
// -1 wall), D.g = permeability k. Radial: inlet disc in the middle,
// outlet outside the plate. Channel: inlet at the left, outlet at the
// right, walls top and bottom.
char* initDomainFS =
	"#version 120\n"
	"uniform vec2 uSize; uniform float uMode; uniform float uSeed; uniform float uNoise; uniform float uR0;\n"
	"float h21(vec2 p){ p = fract(p * vec2(123.34, 456.21) + uSeed); p += dot(p, p + 45.32); return fract(p.x * p.y); }\n"
	"float vnoise(vec2 p){ vec2 i = floor(p); vec2 f = fract(p); f = f * f * (3.0 - 2.0 * f);\n"
	"  return mix(mix(h21(i), h21(i + vec2(1.0, 0.0)), f.x), mix(h21(i + vec2(0.0, 1.0)), h21(i + vec2(1.0, 1.0)), f.x), f.y); }\n"
	"void main(){\n"
	"  vec2 x = gl_FragCoord.xy;\n"
	"  float n = 0.45 * h21(x) + 0.35 * vnoise(x / 3.0) + 0.2 * vnoise(x / 9.0 + 17.0);\n"
	"  float k = 1.0 + uNoise * (2.0 * n - 1.0);\n"
	"  float t = 1.0;\n"
	"  if (uMode < 0.5) {\n"
	"    float r = length(x - 0.5 * uSize);\n"
	"    float R = 0.5 * uSize.x - 3.0;\n"
	"    if (r < uR0) t = 2.0;\n"
	"    if (r > R) t = 0.0;\n"
	"  } else {\n"
	"    if (x.x < 2.0) t = 2.0;\n"
	"    if (x.x > uSize.x - 2.0) t = 0.0;\n"
	"    if (x.y < 1.0 || x.y > uSize.y - 1.0) t = -1.0;\n"
	"  }\n"
	"  gl_FragColor = vec4(t, k, 0.0, 0.0);\n"
	"}\n";

// Initial state: C = (c, arrival*f, f, 0) - f is 1 where the injected fluid
// has arrived (so arrival / f stays exact under linear filtering).
// P = the analytic pressure of the flat front, a warm start.
char* initStateFS =
	"#version 120\n"
	"uniform sampler2D uD; uniform vec2 uSize; uniform float uMode; uniform float uR0; uniform float uX0; uniform float uWhich; uniform float uSeed;\n"
	"void main(){\n"
	"  vec2 x = gl_FragCoord.xy;\n"
	"  vec4 d = texture2D(uD, x / uSize);\n"
	"  float c = 0.0; float p = 0.0;\n"
	"  if (uMode < 0.5) {\n"
	"    float r = length(x - 0.5 * uSize); float R = 0.5 * uSize.x - 3.0;\n"
	"    float a = atan(x.y - 0.5 * uSize.y, x.x - 0.5 * uSize.x); float rr = uX0;\n"
	"    for (int k = 2; k < 14; k++) { float fk = float(k); rr += uX0 * 0.12 / sqrt(fk) * sin(fk * a + 6.2831853 * fract(sin(fk * 12.9898 + uSeed) * 43758.5453)); }\n"
	"    c = 1.0 - smoothstep(rr - 1.0, rr + 1.0, r);\n"
	"    p = clamp(log(R / max(r, 1.0)) / log(R / uR0), 0.0, 1.0);\n"
	"  } else {\n"
	"    c = 1.0 - smoothstep(uX0 - 1.0, uX0 + 1.0, x.x);\n"
	"    p = clamp(1.0 - (x.x - uX0) / (uSize.x - uX0), 0.0, 1.0);\n"
	"  }\n"
	"  if (d.r > 1.5) { c = 1.0; p = 1.0; }\n"
	"  if (d.r > -0.5 && d.r < 0.5) p = 0.0;\n"
	"  float f = step(0.5, c);\n"
	"  if (uWhich > 0.5) gl_FragColor = vec4(p, 0.0, 0.0, 0.0);\n"
	"  else gl_FragColor = vec4(c, 0.0, f, 0.0);\n"
	"}\n";

// The pressure textures hold (p, mobility k*m(c), cell type). This pass
// refreshes the mobility from the new concentration (0 in walls) and the
// fixed pressures of the inlet (1) and the outlet (0).
char* mobFS =
	"#version 120\n"
	"uniform sampler2D uP; uniform sampler2D uC; uniform sampler2D uD; uniform vec2 uSize; uniform float uLnM;\n"
	"void main(){\n"
	"  vec2 uv = gl_FragCoord.xy / uSize;\n"
	"  vec4 d = texture2D(uD, uv);\n"
	"  float p = texture2D(uP, uv).r;\n"
	"  float m = d.g * exp(uLnM * (texture2D(uC, uv).r - 1.0));\n"
	"  if (d.r < -0.5) m = 0.0;\n"
	"  if (d.r > 1.5) p = 1.0;\n"
	"  if (abs(d.r) < 0.5) p = 0.0;\n"
	"  gl_FragColor = vec4(p, m, d.r, 0.0);\n"
	"}\n";

// One quarter of an SOR sweep of div(m grad p) = 0 on the isotropic
// 9-point stencil (axis neighbours weigh 4/6, diagonal ones 1/6, each times
// the harmonic mean of the two mobilities): the cells of one of the four
// 2x2 colours relax towards the weighted mean of their neighbours - no two
// neighbours share a colour, so this is true Gauss-Seidel - the rest are
// copied. The 5-point stencil grew fingers along the grid axes.
char* sorFS =
	"#version 120\n"
	"uniform sampler2D uP; uniform vec2 uSize; uniform vec2 uParity; uniform float uOmega;\n"
	"float face(float a, float b){ return 2.0 * a * b / max(a + b, 1e-30); }\n"
	"void acc(vec2 uv, float W, float m, inout float s, inout float w){\n"
	"  vec4 n = texture2D(uP, uv); float f = W * face(m, n.g); s += f * n.r; w += f; }\n"
	"void main(){\n"
	"  vec2 x = gl_FragCoord.xy; vec2 px = 1.0 / uSize; vec2 uv = x * px;\n"
	"  vec4 c = texture2D(uP, uv);\n"
	"  if (abs(c.b - 1.0) > 0.5 || any(notEqual(mod(floor(x), 2.0), uParity))) { gl_FragColor = c; return; }\n"
	"  float s = 0.0; float w = 0.0;\n"
	"  acc(uv + vec2(px.x, 0.0), 4.0, c.g, s, w); acc(uv - vec2(px.x, 0.0), 4.0, c.g, s, w);\n"
	"  acc(uv + vec2(0.0, px.y), 4.0, c.g, s, w); acc(uv - vec2(0.0, px.y), 4.0, c.g, s, w);\n"
	"  acc(uv + px, 1.0, c.g, s, w); acc(uv - px, 1.0, c.g, s, w);\n"
	"  acc(uv + vec2(px.x, -px.y), 1.0, c.g, s, w); acc(uv - vec2(px.x, -px.y), 1.0, c.g, s, w);\n"
	"  float p = c.r;\n"
	"  if (w > 1e-30) p = mix(c.r, s / w, uOmega);\n"
	"  gl_FragColor = vec4(p, c.gba);\n"
	"}\n";

// Darcy velocity at the cell centre from the same stencil's fluxes:
// u = 1/2 sum over neighbours j of flux_j * e_j (exact for a uniform
// gradient), in cells per unit time. .b = |u| where the front or the
// resident fluid is (0.02 < c < 0.9) - what limits the time step.
char* velFS =
	"#version 120\n"
	"uniform sampler2D uP; uniform sampler2D uC; uniform vec2 uSize;\n"
	"float face(float a, float b){ return 2.0 * a * b / max(a + b, 1e-30); }\n"
	"vec2 fl(vec2 uv, vec2 e, float W, vec4 c, vec2 px){\n"
	"  vec4 n = texture2D(uP, uv + e * px); return W * face(c.g, n.g) * (c.r - n.r) * e; }\n"
	"void main(){\n"
	"  vec2 px = 1.0 / uSize; vec2 uv = gl_FragCoord.xy * px;\n"
	"  vec4 c = texture2D(uP, uv);\n"
	"  vec2 u = fl(uv, vec2(1.0, 0.0), 4.0, c, px) + fl(uv, vec2(-1.0, 0.0), 4.0, c, px)\n"
	"         + fl(uv, vec2(0.0, 1.0), 4.0, c, px) + fl(uv, vec2(0.0, -1.0), 4.0, c, px)\n"
	"         + fl(uv, vec2(1.0, 1.0), 1.0, c, px) + fl(uv, vec2(-1.0, -1.0), 1.0, c, px)\n"
	"         + fl(uv, vec2(1.0, -1.0), 1.0, c, px) + fl(uv, vec2(-1.0, 1.0), 1.0, c, px);\n"
	"  u = u / 12.0;\n"
	"  float cc = texture2D(uC, uv).r;\n"
	"  float lim = 0.0;\n"
	"  if (cc < 0.9 && cc > 0.02) lim = length(u);\n"
	"  gl_FragColor = vec4(u, lim, 0.0);\n"
	"}\n";

// Advection (semi-Lagrangian, RK2 back-trace, displacement clamped) plus
// diffusion uAlpha * laplacian(c) (isotropic 9-point, nothing crosses a
// wall); records the arrival step.
char* advFS =
	"#version 120\n"
	"uniform sampler2D uC; uniform sampler2D uU; uniform sampler2D uD; uniform vec2 uSize; uniform float uDt; uniform float uAlpha; uniform float uStep;\n"
	"vec2 vel(vec2 x){ return texture2D(uU, x / uSize).rg; }\n"
	// Catmull-Rom (clamped to the 4 nearest texels so it cannot overshoot):
	// bilinear smears motion along the diagonals more than along the axes,
	// and that alone grew the fingers along the grid axes
	"float cubic(vec2 x){\n"
	"  vec2 t = x - 0.5; vec2 i = floor(t); vec2 f = t - i;\n"
	"  vec4 wx = vec4(f.x * (-0.5 + f.x * (1.0 - 0.5 * f.x)), 1.0 + f.x * f.x * (-2.5 + 1.5 * f.x), f.x * (0.5 + f.x * (2.0 - 1.5 * f.x)), f.x * f.x * (-0.5 + 0.5 * f.x));\n"
	"  vec4 wy = vec4(f.y * (-0.5 + f.y * (1.0 - 0.5 * f.y)), 1.0 + f.y * f.y * (-2.5 + 1.5 * f.y), f.y * (0.5 + f.y * (2.0 - 1.5 * f.y)), f.y * f.y * (-0.5 + 0.5 * f.y));\n"
	"  float s = 0.0; float lo = 1.0; float hi = 0.0;\n"
	"  for (int b = 0; b < 4; b++) { vec4 r;\n"
	"    for (int a = 0; a < 4; a++) r[a] = texture2D(uC, (i + vec2(float(a) - 0.5, float(b) - 0.5)) / uSize).r;\n"
	"    s += wy[b] * dot(wx, r);\n"
	"    if (b == 1 || b == 2) { lo = min(lo, min(r.y, r.z)); hi = max(hi, max(r.y, r.z)); } }\n"
	"  return clamp(s, lo, hi); }\n"
	"float cAt(vec2 x, float c0){ float t = texture2D(uD, x / uSize).r; float c = texture2D(uC, x / uSize).r; if (t < -0.5) c = c0; return c; }\n"
	"void main(){\n"
	"  vec2 x = gl_FragCoord.xy; vec2 uv = x / uSize;\n"
	"  vec4 d = texture2D(uD, uv);\n"
	"  vec4 s = texture2D(uC, uv);\n"
	"  if (d.r < -0.5) { gl_FragColor = s; return; }\n"
	"  vec2 v1 = vel(x) * uDt; float l1 = length(v1); if (l1 > 3.0) v1 *= 3.0 / l1;\n"
	"  vec2 v2 = vel(x - 0.5 * v1) * uDt; float l2 = length(v2); if (l2 > 3.0) v2 *= 3.0 / l2;\n"
	"  float c = cubic(x - v2);\n"
	"  float ax = cAt(x + vec2(1.0, 0.0), s.r) + cAt(x - vec2(1.0, 0.0), s.r) + cAt(x + vec2(0.0, 1.0), s.r) + cAt(x - vec2(0.0, 1.0), s.r);\n"
	"  float dg = cAt(x + vec2(1.0, 1.0), s.r) + cAt(x - vec2(1.0, 1.0), s.r) + cAt(x + vec2(1.0, -1.0), s.r) + cAt(x - vec2(1.0, -1.0), s.r);\n"
	"  float lap = (4.0 * ax + dg - 20.0 * s.r) / 6.0;\n"
	"  c = clamp(c + uAlpha * lap, 0.0, 1.0);\n"
	"  if (d.r > 1.5) c = 1.0;\n"
	"  vec2 arr = s.gb;\n"
	"  if (arr.y < 0.5 && c > 0.5) arr = vec2(uStep, 1.0);\n"
	"  gl_FragColor = vec4(c, arr, 0.0);\n"
	"}\n";

// Reduction over BLOCKxBLOCK texels: r = max front speed, g = max c of
// cells near the far end (radial: outside 0.9 R, channel: x > 0.9 W).
char* redFS =
	"#version 120\n"
	"uniform sampler2D uU; uniform sampler2D uC; uniform vec2 uSize; uniform float uMode;\n"
	"void main(){\n"
	"  vec2 b = floor(gl_FragCoord.xy) * 8.0;\n"
	"  float mu = 0.0; float mc = 0.0;\n"
	"  for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {\n"
	"    vec2 x = b + vec2(float(i), float(j)) + 0.5;\n"
	"    if (x.x < uSize.x && x.y < uSize.y) {\n"
	"      mu = max(mu, texture2D(uU, x / uSize).b);\n"
	"      float far = 0.0;\n"
	"      if (uMode < 0.5) far = step(0.9 * (0.5 * uSize.x - 3.0), length(x - 0.5 * uSize));\n"
	"      else far = step(0.9 * uSize.x, x.x);\n"
	"      mc = max(mc, far * texture2D(uC, x / uSize).r);\n"
	"    }\n"
	"  }\n"
	"  gl_FragColor = vec4(mu, mc, 0.0, 0.0);\n"
	"}\n";

// Second reduction level: max of BLOCKxBLOCK texels of the first, so only
// a few texels come back to Scinc (a loop over all 9216 of the first level
// cost more frame time than the whole simulation).
char* red2FS =
	"#version 120\n"
	"uniform sampler2D uR; uniform vec2 uSize;\n"
	"void main(){\n"
	"  vec2 b = floor(gl_FragCoord.xy) * 8.0; vec2 m = vec2(0.0);\n"
	"  for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {\n"
	"    vec2 x = b + vec2(float(i), float(j)) + 0.5;\n"
	"    if (x.x < uSize.x && x.y < uSize.y) m = max(m, texture2D(uR, x / uSize).rg);\n"
	"  }\n"
	"  gl_FragColor = vec4(m, 0.0, 0.0);\n"
	"}\n";

// Display: the cell on a light box. The injected fluid is coloured by its
// arrival step (a cosine palette), shaded as if raised by its
// concentration, with a dark rim where it meets the resident oil.
char* showFS =
	"#version 120\n"
	"varying vec2 vUV;\n"
	"uniform sampler2D uC; uniform sampler2D uD; uniform vec2 uSize; uniform vec4 uRect; uniform vec2 uWin;\n"
	"uniform float uMode; uniform float uPeriod; uniform vec3 uPa; uniform vec3 uPb; uniform vec3 uPc; uniform vec3 uPd;\n"
	"uniform vec3 uOil; uniform float uFade; uniform float uNow;\n"
	"vec3 pal(float t){ return uPa + uPb * cos(6.2831853 * (uPc * t + uPd)); }\n"
	"void main(){\n"
	"  vec2 w = vUV * uWin;\n"
	"  vec2 q = (w - uRect.xy) / uRect.zw;\n"            // 0..1 over the grid
	"  vec2 x = q * uSize;\n"
	"  vec3 bg = mix(vec3(0.035, 0.04, 0.05), vec3(0.075, 0.08, 0.095), vUV.y);\n"
	"  float inside; float edge;\n"
	"  float ppx = uSize.x / uRect.z;\n"                  // grid texels per pixel
	"  if (uMode < 0.5) {\n"
	"    float R = 0.5 * uSize.x - 3.0; float r = length(x - 0.5 * uSize);\n"
	"    inside = 1.0 - smoothstep(R - ppx, R, r);\n"
	"    edge = abs(r - R - 2.0 * ppx);\n"
	"  } else {\n"
	"    vec2 e = min(x, uSize - x);\n"
	"    inside = smoothstep(-ppx, 0.0, min(e.x, e.y));\n"
	"    edge = abs(min(e.x, e.y) + 2.0 * ppx);\n"
	"  }\n"
	"  vec2 uv = x / uSize;\n"
	"  vec4 s = texture2D(uC, uv);\n"
	"  float k = texture2D(uD, uv).g;\n"
	"  vec2 h = 1.0 / uSize;\n"
	"  float gx = texture2D(uC, uv + vec2(h.x, 0.0)).r - texture2D(uC, uv - vec2(h.x, 0.0)).r;\n"
	"  float gy = texture2D(uC, uv + vec2(0.0, h.y)).r - texture2D(uC, uv - vec2(0.0, h.y)).r;\n"
	"  vec3 n = normalize(vec3(-gx * 1.6, -gy * 1.6, 1.0));\n"
	"  vec3 L = normalize(vec3(-0.5, 0.6, 0.8));\n"
	"  float dif = max(dot(n, L), 0.0);\n"
	"  float spec = pow(max(dot(reflect(-L, n), vec3(0.0, 0.0, 1.0)), 0.0), 24.0);\n"
	"  float age = s.g / max(s.b, 1e-4);\n"
	"  vec3 inj = pal(age / uPeriod);\n"
	"  float fresh = exp(-max(uNow - age, 0.0) / (0.15 * uPeriod));\n"   // newest fluid glows
	"  inj = inj * (0.62 + 0.45 * dif) + 0.35 * fresh * inj + 0.35 * spec;\n"
	"  vec3 oil = uOil * (0.9 + 0.3 * (k - 1.0)) * (0.75 + 0.35 * dif);\n"
	"  float aa = 0.6 * fwidth(s.r) + 1e-3;\n"
	"  float cv = smoothstep(0.5 - aa, 0.5 + aa, s.r);\n"
	"  float rim = 1.0 - 0.55 * exp(-pow((s.r - 0.5) / (2.5 * aa + 0.08), 2.0));\n"
	"  vec3 col = mix(oil, inj, cv) * rim;\n"
	"  col = mix(col, vec3(0.0), (1.0 - uFade));\n"
	"  vec3 glass = vec3(0.55, 0.62, 0.7) * exp(-edge / (1.5 * ppx + 0.5)) * 0.6;\n"
	"  vec3 o = mix(bg, col, inside) + glass;\n"
	"  gl_FragColor = vec4(pow(o, vec3(1.0 / 1.1)), 1.0);\n"
	"}\n";

// ---------------------------------------------------------------- state
int progInitD = 0;
int progInitS = 0;
int progMob = 0;
int progSor = 0;
int progVel = 0;
int progAdv = 0;
int progRed = 0;
int progRed2 = 0;
int progShow = 0;

int GW = 512;            // grid size
int GH = 512;
int RW = 64;             // reduction size
int RH = 64;
int R2W = 8;
int R2H = 8;
int mode = 0;            // 0 radial, 1 channel

int texD = 0;
int texU = 0;
int texR = 0;
int texR2 = 0;
int texP[2];
int texC[2];
int fbD = 0;
int fbU = 0;
int fbR = 0;
int fbR2 = 0;
int fbP[2];
int fbC[2];
int curP = 0;
int curC = 0;

float red[MAXRED * 4];

int seed = 1;
float lnM = 4.6;         // ln(viscosity ratio)
float alpha = 0.06;      // diffusion per step
float noiseAmp = 0.2;
float r0 = 5.0;
float x0 = 6.0;
int sorIters = 6;        // SOR sweeps per step (4 passes each)
float omega = 1.85;
float cfl = 0.5;         // front displacement per step, in cells
int speed = 1;           // steps per frame on the radial grid; the channel takes 3x
float dtSim = 1000.0;
int stepNo = 0;
float period = 500.0;    // steps per colour cycle
int palette = 0;
int done = 0;            // the front has reached the far end
float doneTime = 0.0;
float fade = 0.0;        // 0..1 fade-in, then out before the next pattern
int restarting = 0;

// cosine palettes: a + b cos(2 pi (c t + d))
float pa[3];
float pb[3];
float pc[3];
float pd[3];
float oil[3];

float frand(float m)
{
	seed = seed * 1103515245 + 12345;
	int v = (seed >> 8) & 0xffff;
	return m * v / 65536.0;
}

void Set3(float* v, float a, float b, float c)
{
	v[0] = a;
	v[1] = b;
	v[2] = c;
}

void SetPalette(int i)
{
	palette = i;
	if (i == 0)          // ink: blue, cyan, violet over honey
	{
		Set3(pa, 0.45, 0.45, 0.6);
		Set3(pb, 0.35, 0.35, 0.35);
		Set3(pc, 1.0, 1.0, 1.0);
		Set3(pd, 0.55, 0.65, 0.75);
		Set3(oil, 0.42, 0.22, 0.06);
	}
	else if (i == 1)     // rainbow over dark oil
	{
		Set3(pa, 0.5, 0.5, 0.5);
		Set3(pb, 0.5, 0.5, 0.5);
		Set3(pc, 1.0, 1.0, 1.0);
		Set3(pd, 0.0, 0.33, 0.67);
		Set3(oil, 0.10, 0.09, 0.08);
	}
	else if (i == 2)     // fire into blue-black
	{
		Set3(pa, 0.6, 0.35, 0.15);
		Set3(pb, 0.4, 0.3, 0.15);
		Set3(pc, 1.0, 1.0, 1.0);
		Set3(pd, 0.0, 0.1, 0.2);
		Set3(oil, 0.05, 0.09, 0.16);
	}
	else                 // milk and mint into tea
	{
		Set3(pa, 0.7, 0.8, 0.75);
		Set3(pb, 0.2, 0.15, 0.2);
		Set3(pc, 1.0, 1.0, 1.0);
		Set3(pd, 0.3, 0.2, 0.5);
		Set3(oil, 0.30, 0.16, 0.08);
	}
}

void Quad()
{
	glBegin(GL_QUADS);
	glVertex2f(-1.0, -1.0);
	glVertex2f(1.0, -1.0);
	glVertex2f(1.0, 1.0);
	glVertex2f(-1.0, 1.0);
	glEnd();
}

void Tex(int unit, int tex, int prog, char* name)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(GL_TEXTURE_2D, tex);
	glUniform1i(glGetUniformLocation(prog, name), unit);
}

void U1(int prog, char* name, float v)
{
	glUniform1f(glGetUniformLocation(prog, name), v);
}

void USize(int prog)
{
	glUniform2f(glGetUniformLocation(prog, "uSize"), GW, GH);
}

void Target(int fb, int w, int h)
{
	glwBindFramebuffer(fb);
	glViewport(0, 0, w, h);
}

void FreeGrid()
{
	if (texD == 0)
		return;
	glwDeleteFramebuffer(fbD);
	glwDeleteFramebuffer(fbU);
	glwDeleteFramebuffer(fbR);
	glwDeleteFramebuffer(fbR2);
	glwDeleteTexture(texD);
	glwDeleteTexture(texU);
	glwDeleteTexture(texR);
	glwDeleteTexture(texR2);
	for (int i = 0; i < 2; i++)
	{
		glwDeleteFramebuffer(fbP[i]);
		glwDeleteFramebuffer(fbC[i]);
		glwDeleteTexture(texP[i]);
		glwDeleteTexture(texC[i]);
	}
	texD = 0;
}

int MakeGrid()
{
	FreeGrid();
	if (mode == 0)
	{
		GW = 768;
		GH = 768;
	}
	else
	{
		GW = 960;
		GH = 200;
	}
	RW = (GW + BLOCK - 1) / BLOCK;
	RH = (GH + BLOCK - 1) / BLOCK;
	R2W = (RW + BLOCK - 1) / BLOCK;
	R2H = (RH + BLOCK - 1) / BLOCK;
	texD = glwFloatTexture(GW, GH, GL_NEAREST);
	texU = glwFloatTexture(GW, GH, GL_LINEAR);
	texR = glwFloatTexture(RW, RH, GL_NEAREST);
	texR2 = glwFloatTexture(R2W, R2H, GL_NEAREST);
	fbD = glwTextureFramebuffer(texD);
	fbU = glwTextureFramebuffer(texU);
	fbR = glwTextureFramebuffer(texR);
	fbR2 = glwTextureFramebuffer(texR2);
	for (int i = 0; i < 2; i++)
	{
		texP[i] = glwFloatTexture(GW, GH, GL_NEAREST);
		texC[i] = glwFloatTexture(GW, GH, GL_LINEAR);
		fbP[i] = glwTextureFramebuffer(texP[i]);
		fbC[i] = glwTextureFramebuffer(texC[i]);
	}
	if (fbD == 0 || fbU == 0 || fbR == 0 || fbR2 == 0 || fbP[1] == 0 || fbC[1] == 0)
		return 0;
	return 1;
}

// A new pattern: random parameters (unless kept), domain, initial state.
void NewPattern(int randomize)
{
	if (randomize)
	{
		lnM = 3.4 + frand(2.2);
		// a sharper interface than this grows the fingers along the grid axes;
		// the higher the viscosity ratio, the more diffusion that takes
		alpha = (0.045 + frand(0.03)) * lnM / 3.6;
		SetPalette(int(frand(4.0)));
	}
	noiseAmp = 0.3 + frand(0.2);
	r0 = 4.0 + frand(3.0);
	period = 700.0 + frand(700.0);
	if (mode == 1)
		period = period * 1.6;

	glDisable(GL_BLEND);
	glUseProgram(progInitD);
	USize(progInitD);
	U1(progInitD, "uMode", mode);
	U1(progInitD, "uSeed", frand(1000.0));
	U1(progInitD, "uNoise", noiseAmp);
	U1(progInitD, "uR0", r0);
	Target(fbD, GW, GH);
	Quad();

	glUseProgram(progInitS);
	USize(progInitS);
	Tex(0, texD, progInitS, "uD");
	U1(progInitS, "uMode", mode);
	U1(progInitS, "uR0", r0);
	if (mode == 0)
		U1(progInitS, "uX0", r0 + 8.0 + frand(6.0));    // the initial blob, randomly wavy
	else
		U1(progInitS, "uX0", x0);
	U1(progInitS, "uSeed", frand(100.0));
	for (int i = 0; i < 2; i++)
	{
		U1(progInitS, "uWhich", 1.0);
		Target(fbP[i], GW, GH);
		Quad();
		U1(progInitS, "uWhich", 0.0);
		Target(fbC[i], GW, GH);
		Quad();
	}
	curP = 0;
	curC = 0;
	stepNo = 0;
	dtSim = 1.0;
	done = 0;
	restarting = 0;
	fade = 0.0;
	glwBindFramebuffer(0);
}

// One time step: mobility, pressure, velocity, advection.
void Step()
{
	glUseProgram(progMob);
	USize(progMob);
	U1(progMob, "uLnM", lnM);
	Tex(0, texP[curP], progMob, "uP");
	Tex(1, texC[curC], progMob, "uC");
	Tex(2, texD, progMob, "uD");
	Target(fbP[1 - curP], GW, GH);
	Quad();
	curP = 1 - curP;

	glUseProgram(progSor);
	USize(progSor);
	U1(progSor, "uOmega", omega);
	int lPar = glGetUniformLocation(progSor, "uParity");
	glUniform1i(glGetUniformLocation(progSor, "uP"), 0);
	glActiveTexture(GL_TEXTURE0);
	for (int i = 0; i < sorIters * 4; i++)
	{
		glBindTexture(GL_TEXTURE_2D, texP[curP]);
		glUniform2f(lPar, i & 1, (i >> 1) & 1);
		Target(fbP[1 - curP], GW, GH);
		Quad();
		curP = 1 - curP;
	}

	glUseProgram(progVel);
	USize(progVel);
	Tex(0, texP[curP], progVel, "uP");
	Tex(1, texC[curC], progVel, "uC");
	Target(fbU, GW, GH);
	Quad();

	glUseProgram(progAdv);
	USize(progAdv);
	U1(progAdv, "uDt", dtSim);
	U1(progAdv, "uAlpha", alpha);
	U1(progAdv, "uStep", stepNo);
	Tex(0, texC[curC], progAdv, "uC");
	Tex(1, texU, progAdv, "uU");
	Tex(2, texD, progAdv, "uD");
	Target(fbC[1 - curC], GW, GH);
	Quad();
	curC = 1 - curC;
	stepNo = stepNo + 1;
}

// Max front speed -> next time step; is the front at the far end yet?
void Measure()
{
	glUseProgram(progRed);
	USize(progRed);
	U1(progRed, "uMode", mode);
	Tex(0, texU, progRed, "uU");
	Tex(1, texC[curC], progRed, "uC");
	Target(fbR, RW, RH);
	Quad();
	glUseProgram(progRed2);
	glUniform2f(glGetUniformLocation(progRed2, "uSize"), RW, RH);
	Tex(0, texR, progRed2, "uR");
	Target(fbR2, R2W, R2H);
	Quad();
	glwReadPixelsF(0, 0, R2W, R2H, red);
	float mu = 0.0;
	float mc = 0.0;
	int n = R2W * R2H * 4;
	for (int i = 0; i < n; i += 4)
	{
		if (red[i] > mu)
			mu = red[i];
		if (red[i + 1] > mc)
			mc = red[i + 1];
	}
	if (mu > 1e-9)
	{
		float want = cfl / mu;
		// change smoothly: the front speed jumps when a finger turns up
		if (want > dtSim * 1.5)
			want = dtSim * 1.5;
		dtSim = want;
	}
	if (mc > 0.5 && !done)
	{
		done = 1;
		doneTime = glwTime();
	}
	glwBindFramebuffer(0);
}

// where the grid goes in the window: fitted with a margin, pixels
float rx = 0.0;
float ry = 0.0;
float rw = 1.0;
float rh = 1.0;

void Fit(int ww, int wh)
{
	float m = 0.92;
	float s = m * ww / GW;
	if (m * wh / GH < s)
		s = m * wh / GH;
	rw = GW * s;
	rh = GH * s;
	rx = (ww - rw) * 0.5;
	ry = (wh - rh) * 0.5;
}

void Show(int ww, int wh)
{
	Fit(ww, wh);
	glwBindFramebuffer(0);
	glViewport(0, 0, ww, wh);
	glUseProgram(progShow);
	USize(progShow);
	Tex(0, texC[curC], progShow, "uC");
	Tex(1, texD, progShow, "uD");
	glUniform4f(glGetUniformLocation(progShow, "uRect"), rx, ry, rw, rh);
	glUniform2f(glGetUniformLocation(progShow, "uWin"), ww, wh);
	U1(progShow, "uMode", mode);
	U1(progShow, "uPeriod", period);
	U1(progShow, "uFade", fade);
	U1(progShow, "uNow", stepNo);
	glUniform3f(glGetUniformLocation(progShow, "uPa"), pa[0], pa[1], pa[2]);
	glUniform3f(glGetUniformLocation(progShow, "uPb"), pb[0], pb[1], pb[2]);
	glUniform3f(glGetUniformLocation(progShow, "uPc"), pc[0], pc[1], pc[2]);
	glUniform3f(glGetUniformLocation(progShow, "uPd"), pd[0], pd[1], pd[2]);
	glUniform3f(glGetUniformLocation(progShow, "uOil"), oil[0], oil[1], oil[2]);
	Quad();
	glActiveTexture(GL_TEXTURE0);
}

int Build(char* fs)
{
	int p = glwCreateProgram(quadVS, fs);
	return p;
}

int main(int argc, pchar* argv)
{
	int ww = 1100;
	int wh = 860;
	int shotAt = -1;     // [w h [steps]]: save a picture at that step and quit,
	                     // 0 = once the front has arrived (for testing)
	if (argc >= 4)
	{
		SToken t3[16];
		MakeTokens(t3, argv[3]);
		if (t3[0].IsNumber())
			shotAt = int(t3[0].GetNumber());
	}
	if (argc >= 3)
	{
		SToken t[16];
		MakeTokens(t, argv[1]);
		if (t[0].IsNumber())
			ww = int(t[0].GetNumber());
		MakeTokens(t, argv[2]);
		if (t[0].IsNumber())
			wh = int(t[0].GetNumber());
	}
	if (!glwInit(ww, wh, "Scinc Viscous Fingers"))
	{
		printf("Cannot open OpenGL window\n");
		return 1;
	}
	seed = glwRandomSeed();
	progInitD = Build(initDomainFS);
	progInitS = Build(initStateFS);
	progMob = Build(mobFS);
	progSor = Build(sorFS);
	progVel = Build(velFS);
	progAdv = Build(advFS);
	progRed = Build(redFS);
	progRed2 = Build(red2FS);
	progShow = Build(showFS);
	if (progInitD == 0 || progInitS == 0 || progMob == 0 || progSor == 0 || progVel == 0 || progAdv == 0 || progRed == 0 || progRed2 == 0 || progShow == 0)
		return 1;
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_DEPTH_TEST);

	if (frand(1.0) < 0.25)
		mode = 1;
	if (!MakeGrid())
		return 1;
	SetPalette(0);
	NewPattern(1);

	int paused = 0;
	int fullscreen = 0;
	int saveNext = 0;
	int running = 1;
	int frames = 0;
	double tPrev = glwTime();
	double tRate = tPrev;

	while (running && glwPoll())
	{
		double now = glwTime();
		float dt = now - tPrev;
		tPrev = now;
		if (dt > 0.1)
			dt = 0.1;

		int key = glwGetKey();
		while (key != 0)
		{
			if (key == GLW_KEY_ESC || key == 'q' || key == 'Q')
				running = 0;
			else if (key == 'n' || key == 'N')
				NewPattern(1);
			else if (key == 'm' || key == 'M')
			{
				mode = 1 - mode;
				if (!MakeGrid())
					return 1;
				NewPattern(0);
			}
			else if (key == ']' && lnM < 6.5)
			{
				lnM = lnM + 0.4;
				NewPattern(0);
			}
			else if (key == '[' && lnM > 1.5)
			{
				lnM = lnM - 0.4;
				NewPattern(0);
			}
			else if (key == '.' && alpha < 0.24)
			{
				alpha = alpha * 1.4;
				NewPattern(0);
			}
			else if (key == ',' && alpha > 0.012)
			{
				alpha = alpha / 1.4;
				NewPattern(0);
			}
			else if ((key == '+' || key == '=') && speed < 6)
				speed = speed + 1;
			else if (key == '-' && speed > 1)
				speed = speed - 1;
			else if (key == 'c' || key == 'C')
				SetPalette((palette + 1) % 4);
			else if (key == ' ')
				paused = 1 - paused;
			else if (key == 'f' || key == 'F')
			{
				fullscreen = 1 - fullscreen;
				glwSetFullscreen(fullscreen);
			}
			else if (key == 's' || key == 'S')
				saveNext = 1;
			key = glwGetKey();
		}

		if (!paused)
		{
			if (!done)
			{
				int steps = speed;
				if (mode == 1)
					steps = speed * 3;
				for (int i = 0; i < steps; i++)
					Step();
				Measure();
			}
			if (fade < 1.0 && !restarting)
			{
				fade = fade + dt / 1.5;
				if (fade > 1.0)
					fade = 1.0;
			}
			// admire the finished pattern, then fade out and start anew
			if (done && !restarting && now - doneTime > 6.0)
				restarting = 1;
			if (restarting)
			{
				fade = fade - dt / 2.0;
				if (fade <= 0.0)
				{
					if (frand(1.0) < 0.25)
					{
						mode = 1 - mode;
						if (!MakeGrid())
							return 1;
					}
					NewPattern(1);
				}
			}
		}

		ww = glwWidth();
		wh = glwHeight();
		Show(ww, wh);
		if ((shotAt > 0 && stepNo >= shotAt) || (shotAt == 0 && done))
		{
			fade = 1.0;
			Show(ww, wh);
			glwSaveBMP("viscous_fingers.bmp");
			printf("step %d, saved viscous_fingers.bmp\n", stepNo);
			running = 0;
		}
		if (saveNext)
		{
			if (glwSaveBMP("viscous_fingers.bmp"))
				printf("saved viscous_fingers.bmp\n");
			saveNext = 0;
		}
		glwSwap();

		frames = frames + 1;
		if (now - tRate >= 2.0)
		{
			char title[160];
			snprintf(title, 160, "Scinc Viscous Fingers - M=%.0f  step %d  dt %.3g  %.0f fps", exp(lnM), stepNo, dtSim, frames / (now - tRate));
			glwSetTitle(title);
			frames = 0;
			tRate = now;
		}
	}
	FreeGrid();
	glwDone();
	return 0;
}
