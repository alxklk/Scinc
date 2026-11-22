// differential_growth.cpp - a growing thread that folds itself to fill the plane.
//
// Differential growth: a closed loop of points, a rubber thread that keeps
// getting longer. Every point is pulled towards the middle of its two
// neighbours (the thread stays smooth) and pushed away from every other point
// nearby, including far parts of the thread that come close (it never
// crosses itself). An edge that gets stretched past a set length is split in
// two, and the repulsion between neighbours keeps stretching them, so the
// thread grows all the time. A loop that grows but must not cross itself has
// to buckle: it folds into wiggles, wiggles of wiggles, and fills the plate
// with strands about one repulsion radius apart, like brain coral.
//
// Curly cord mode (M): a white cord with little loops, as a cord dropped on a
// table. It starts as a loop in the middle of the plate and grows everywhere
// there is room, slowly, with bending stiffness (a fourth-difference force),
// so it lies in long smooth meanders and stops while there is still space.
// Now and then a point with room around it becomes a curl: it keeps a wider
// space free (its push reaches further, and its edge distance takes the loop
// into account) and is drawn as a round loop where the cord runs back, round
// and on, crossing itself (a prolate trochoid). The drawn path is smoothed by
// a Catmull-Rom spline. Plates: circle, square, heart (B).
//
// The simulation runs in Scinc (a spatial hash grid finds the neighbours);
// GL draws the inside of the loop through the stencil buffer (a triangle fan
// that inverts the stencil fills by the even-odd rule) and the thread as a
// thick strip coloured by where along the original loop each point came
// from, so the colours show how every part of the thread was stretched.
//
//   ./build_so.sh           (once, builds scgl_dl.so)
//   Scinc differential_growth.cpp [w h]
//
// Keys: N new pattern, M coral / curly cord, D drawing (filled / thread /
//       thin line), C colours, B plate (circle / square / heart / none),
//       - / + speed, space pause,
//       F fullscreen, S save differential_growth.bmp, Esc/Q quit.

#include <stdio.h>
#include "scgl.h"
#include "../../algorithm/Token.h"
#include "../../algorithm/Lex.h"

typedef char* pchar;

#define MAXN 5000        // points at most: the thread stops growing here
#define GRID 96          // hash grid cells per side
#define GRIDN 9216
#define PI 3.14159265358979

// ---- the thread
float px[MAXN];
float py[MAXN];
float qx[MAXN];          // positions after this step
float qy[MAXN];
float pu[MAXN];          // where along the first loop the point came from, 0..1
int crowd[MAXN];        // points of other strands within R
int curlS[MAXN];         // a curl drawn at this point: its side, +1 or -1; 0 none
float ex2[MAXN];         // the curls' extra push, gathered before the step
float ey2[MAXN];
int nxt[MAXN];
int prv[MAXN];
int n = 0;

// ---- the hash grid: cell heads and a chain through the points
int head[GRIDN];
int link[MAXN];
int cellOf[MAXN];

// ---- parameters, in units of the repulsion radius
float R = 1.0;           // repulsion radius: the spacing the strands settle at
float restLen = 0.45;    // the springs between neighbours
float maxEdge = 0.75;    // an edge stretched past this is split
float kSpring = 0.3;
float kBend = 0.12;      // pull towards the neighbours' middle
float kRep = 0.35;       // push from points nearer than R
float maxMove = 0.1;     // per step
float growth = 0.004;    // new points per step, per point with room around it
float bound = 22.0;      // plate radius (or half side)
int boundKind = 0;       // 0 circle, 1 square, 2 heart, 3 none
int curly = 0;           // curly cord mode
int curlyMax = 900;      // the cord stops growing at this many points
#define CURLPTS 24       // a curl drawn with this many points
#define CURLROOM 2.0     // the room a curl keeps around it (its push radius)
float curlR = 0.5;       // a curl's radius
float cellSize = 0.5;    // world units per grid cell, set by NewPattern
int seed = 1;
int stepNo = 0;
int lastN = 0;           // to tell when growth has stalled
int lastStep = 0;
int full = 0;            // frames since the thread stopped growing
int fadeIn = 0;

// ---- drawing
int drawMode = 0;        // 0 filled, 1 thread only, 2 thin line
int palette = 0;
#define MAXP 12000        // drawn path points: the thread plus its curls
float pathX[MAXP];
float pathY[MAXP];
float pathU[MAXP];
int np = 0;
float rawX[MAXP];        // the path before smoothing
float rawY[MAXP];
float rawU[MAXP];
float vtx[MAXP * 4 + 8];     // triangle strip: two vertices per path point, x y
float col[MAXP * 8 + 16];    // their colours, r g b a
float fan[MAXP * 2 + 4];
float pa[3];
float pb[3];
float pd[3];
float fillCol[3];
float bgCol[3];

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

// cosine palettes a + b cos(2 pi (t + d)), and the inside and background colours
void SetPalette(int i)
{
	palette = i;
	if (i == 0)          // coral on deep blue
	{
		Set3(pa, 0.78, 0.45, 0.42);
		Set3(pb, 0.22, 0.25, 0.2);
		Set3(pd, 0.0, 0.1, 0.25);
		Set3(fillCol, 0.36, 0.12, 0.17);
		Set3(bgCol, 0.02, 0.04, 0.09);
	}
	else if (i == 1)     // rainbow on black
	{
		Set3(pa, 0.55, 0.55, 0.55);
		Set3(pb, 0.45, 0.45, 0.45);
		Set3(pd, 0.0, 0.33, 0.67);
		Set3(fillCol, 0.12, 0.12, 0.16);
		Set3(bgCol, 0.0, 0.0, 0.0);
	}
	else if (i == 2)     // moss and gold
	{
		Set3(pa, 0.6, 0.62, 0.3);
		Set3(pb, 0.3, 0.25, 0.2);
		Set3(pd, 0.1, 0.2, 0.4);
		Set3(fillCol, 0.12, 0.22, 0.10);
		Set3(bgCol, 0.03, 0.03, 0.02);
	}
	else if (i == 3)     // ink on paper
	{
		Set3(pa, 0.25, 0.3, 0.45);
		Set3(pb, 0.15, 0.15, 0.2);
		Set3(pd, 0.6, 0.5, 0.4);
		Set3(fillCol, 0.78, 0.72, 0.60);
		Set3(bgCol, 0.93, 0.91, 0.86);
	}
	else                 // a white cord on black
	{
		Set3(pa, 0.96, 0.96, 0.96);
		Set3(pb, 0.0, 0.0, 0.0);
		Set3(pd, 0.0, 0.0, 0.0);
		Set3(fillCol, 0.10, 0.10, 0.10);
		Set3(bgCol, 0.0, 0.0, 0.0);
	}
}

// Signed distance to the heart plate (negative inside), world units: the heart
// of Inigo Quilez's sdHeart (a square on its corner with a half disc on each
// upper side), point down, scaled to fill the plate's square.
float HeartScale()
{
	return 2.0 * bound / 1.18;
}

float HeartSd(float wx, float wy)
{
	float S = HeartScale();
	float x = wx / S;
	float y = wy / S + 0.53;
	if (x < 0.0) x = -x;
	float d = 0.0;
	if (y + x > 1.0)
	{
		float dx = x - 0.25;
		float dy = y - 0.75;
		d = sqrt(dx * dx + dy * dy) - 0.35355339;
	}
	else
	{
		float ax = x;
		float ay = y - 1.0;
		float d1 = ax * ax + ay * ay;
		float t = 0.5 * (x + y);
		if (t < 0.0) t = 0.0;
		float bx = x - t;
		float by = y - t;
		float d2 = bx * bx + by * by;
		if (d2 < d1) d1 = d2;
		d = sqrt(d1);
		if (x < y) d = -d;
	}
	return d * S;
}

// A curl at point i, unless another is within 8 points along the cord.
void SeedCurl(int i)
{
	int u = i;
	int v = i;
	for (int m = 0; m < 8; m++)
	{
		if (curlS[u] != 0 || curlS[v] != 0)
			return;
		u = prv[u];
		v = nxt[v];
	}
	curlS[i] = 1;
	if (frand(1.0) < 0.5)
		curlS[i] = -1;
}

// A point at t (0..1, by length) along the plate's outline shrunk by f about
// its middle, into olX, olY; olLen is the outline's length.
float olX = 0.0;
float olY = 0.0;
float olLen = 0.0;

void Outline(float t, float f)
{
	if (boundKind == 2)
	{
		// the heart, in its own units: up the right side, over the two half
		// discs, down the left side (lengths 0.7071, 1.1107, 1.1107, 0.7071)
		float S = HeartScale();
		float L = t * 3.6357;
		float x = 0.0;
		float y = 0.0;
		if (L < 0.7071)
		{
			x = L / 1.41421356;
			y = x;
		}
		else if (L < 1.8178)
		{
			float a = -PI / 4.0 + (L - 0.7071) / 0.35355339;
			x = 0.25 + 0.35355339 * cos(a);
			y = 0.75 + 0.35355339 * sin(a);
		}
		else if (L < 2.9286)
		{
			float a = PI / 4.0 + (L - 1.8178) / 0.35355339;
			x = -0.25 + 0.35355339 * cos(a);
			y = 0.75 + 0.35355339 * sin(a);
		}
		else
		{
			x = -(3.6357 - L) / 1.41421356;
			y = -x;
		}
		olX = x * f * S;
		olY = ((y - 0.5) * f + 0.5 - 0.53) * S;
		olLen = 3.6357 * f * S;
	}
	else if (boundKind == 1)
	{
		float L = t * 4.0;
		float h = bound * f;
		if (L < 1.0) { olX = h; olY = -h + 2.0 * h * L; }
		else if (L < 2.0) { olX = h - 2.0 * h * (L - 1.0); olY = h; }
		else if (L < 3.0) { olX = -h; olY = h - 2.0 * h * (L - 2.0); }
		else { olX = -h + 2.0 * h * (L - 3.0); olY = -h; }
		olLen = 8.0 * h;
	}
	else
	{
		float r = bound * f;
		if (boundKind == 3)
			r = r * 0.7;
		olX = r * cos(t * 2.0 * PI);
		olY = r * sin(t * 2.0 * PI);
		olLen = 2.0 * PI * r;
	}
}

void NewPattern()
{
	bound = 21.0 + frand(3.0);
	if (curly)
		bound = 9.5 + frand(1.5);
	if (curly)
	{
		// the cord starts as a loop along the inside of the plate and grows
		// everywhere at once
		Outline(0.0, 0.35);
		int m = int(olLen / (restLen * 1.1));
		if (m > 900) m = 900;
		n = m;
		for (int i = 0; i < m; i++)
		{
			Outline(i * 1.0 / m, 0.35);
			px[i] = olX + frand(0.1) - 0.05;
			py[i] = olY + frand(0.1) - 0.05;
			pu[i] = i * 1.0 / m;
			curlS[i] = 0;
			nxt[i] = (i + 1) % m;
			prv[i] = (i + m - 1) % m;
		}
		cellSize = 2.0 * (bound + 2.0) / GRID;
		if (cellSize < R)
			cellSize = R;
		stepNo = 0;
		lastN = n;
		lastStep = 0;
		full = 0;
		fadeIn = 0;
		return;
	}
	// a small wobbly circle
	int n0 = 40;
	float r0 = 2.5;
	float ph1 = frand(6.283);
	float ph2 = frand(6.283);
	float cx = frand(4.0) - 2.0;
	float cy = frand(4.0) - 2.0;
	n = n0;
	for (int i = 0; i < n0; i++)
	{
		float a = i * 2.0 * PI / n0;
		float r = r0 * (1.0 + 0.15 * sin(3.0 * a + ph1) + 0.1 * sin(5.0 * a + ph2));
		px[i] = cx + r * cos(a);
		py[i] = cy + r * sin(a);
		pu[i] = i * 1.0 / n0;
		curlS[i] = 0;
		nxt[i] = (i + 1) % n0;
		prv[i] = (i + n0 - 1) % n0;
	}
	if (boundKind == 2)
	{
		// start in the heart's middle
		for (int i = 0; i < n0; i++)
			py[i] = py[i] - cy - 1.0;
	}
	cellSize = 2.0 * (bound + 2.0) / GRID;
	if (cellSize < R)
		cellSize = R;
	stepNo = 0;
	lastN = n;
	lastStep = 0;
	full = 0;
	fadeIn = 0;
}

int CellOf(float x, float y)
{
	int cx = int((x + bound + 2.0) / cellSize);
	int cy = int((y + bound + 2.0) / cellSize);
	if (cx < 0) cx = 0;
	if (cy < 0) cy = 0;
	if (cx >= GRID) cx = GRID - 1;
	if (cy >= GRID) cy = GRID - 1;
	return cy * GRID + cx;
}

void Step()
{
	for (int c = 0; c < GRIDN; c++)
		head[c] = -1;
	for (int i = 0; i < n; i++)
	{
		int c = CellOf(px[i], py[i]);
		cellOf[i] = c;
		link[i] = head[c];
		head[c] = i;
	}
	float R2 = R * R;
	// a curl keeps CURLROOM of room: its push goes both ways, so it is
	// gathered first (two cells around, as CURLROOM > the cell size)
	for (int i = 0; i < n; i++)
	{
		ex2[i] = 0.0;
		ey2[i] = 0.0;
	}
	if (curly)
		for (int i = 0; i < n; i++)
		{
			if (curlS[i] == 0)
				continue;
			int c = cellOf[i];
			int cx = c % GRID;
			int cy = c / GRID;
			int a = prv[i];
			int b = nxt[i];
			int a2 = prv[a];
			int b2 = nxt[b];
			for (int gy = cy - 2; gy <= cy + 2; gy++)
				for (int gx = cx - 2; gx <= cx + 2; gx++)
				{
					if (gx < 0 || gy < 0 || gx >= GRID || gy >= GRID)
						continue;
					int j = head[gy * GRID + gx];
					while (j >= 0)
					{
						float dx = px[i] - px[j];
						float dy = py[i] - py[j];
						float d2 = dx * dx + dy * dy;
						if (d2 < CURLROOM * CURLROOM)
							if (j != i && j != a && j != b && j != a2 && j != b2)
							{
								float d = sqrt(d2) + 0.0001;
								float f = kRep * (CURLROOM - d) / (CURLROOM * d);
								ex2[i] = ex2[i] + dx * f;
								ey2[i] = ey2[i] + dy * f;
								ex2[j] = ex2[j] - dx * f;
								ey2[j] = ey2[j] - dy * f;
								crowd[i] = crowd[i] + 1;
							}
						j = link[j];
					}
				}
		}
	for (int i = 0; i < n; i++)
	{
		float x = px[i];
		float y = py[i];
		// smoothing: towards the middle of the two neighbours
		int a = prv[i];
		int b = nxt[i];
		float kb = kBend;
		if (curly)
			kb = 0.05;
		float fx = kb * ((px[a] + px[b]) * 0.5 - x);
		float fy = kb * ((py[a] + py[b]) * 0.5 - y);
		fx = fx + ex2[i];
		fy = fy + ey2[i];
		if (curly)
		{
			// bending stiffness (the fourth difference): the cord resists bending,
			// so it buckles into long smooth meanders instead of a fine comb
			int aa = prv[a];
			int bb = nxt[b];
			fx = fx - 0.04 * (px[aa] - 4.0 * px[a] + 6.0 * x - 4.0 * px[b] + px[bb]);
			fy = fy - 0.04 * (py[aa] - 4.0 * py[a] + 6.0 * y - 4.0 * py[b] + py[bb]);
		}
		// springs to both neighbours
		float ex = px[a] - x;
		float ey = py[a] - y;
		float el = sqrt(ex * ex + ey * ey) + 0.0001;
		float sp = kSpring * (el - restLen) / el;
		fx = fx + ex * sp;
		fy = fy + ey * sp;
		ex = px[b] - x;
		ey = py[b] - y;
		el = sqrt(ex * ex + ey * ey) + 0.0001;
		sp = kSpring * (el - restLen) / el;
		fx = fx + ex * sp;
		fy = fy + ey * sp;
		// the thread's own next points don't push: only parts that fold back
		int a2 = prv[a];
		int b2 = nxt[b];
		// repulsion from every point within R
		int c = cellOf[i];
		int cx = c % GRID;
		int cy = c / GRID;
		float rx = 0.0;
		float ry = 0.0;
		int cnt = 0;
		for (int gy = cy - 1; gy <= cy + 1; gy++)
		{
			if (gy < 0 || gy >= GRID)
				continue;
			for (int gx = cx - 1; gx <= cx + 1; gx++)
			{
				if (gx < 0 || gx >= GRID)
					continue;
				int j = head[gy * GRID + gx];
				while (j >= 0)
				{
					float dx = x - px[j];
					float dy = y - py[j];
					float d2 = dx * dx + dy * dy;
					if (d2 < R2)
						if (j != i && j != a && j != b && j != a2 && j != b2)
						{
							float d = sqrt(d2) + 0.0001;
							float s = (R - d) / (R * d);
							rx = rx + dx * s;
							ry = ry + dy * s;
							cnt = cnt + 1;
						}
					j = link[j];
				}
			}
		}
		fx = fx + kRep * rx;
		fy = fy + kRep * ry;
		// the plate's edge pushes back (a curl's point keeps its loop inside)
		float mg = R;
		if (curlS[i] != 0)
			mg = R + 2.0 * curlR;
		if (boundKind == 0)
		{
			float r = sqrt(x * x + y * y);
			if (r > bound - mg)
			{
				float o = (r - bound + mg) / r;
				fx = fx - x * o * 0.5;
				fy = fy - y * o * 0.5;
			}
		}
		else if (boundKind == 1)
		{
			if (x > bound - mg) fx = fx - (x - bound + mg) * 0.5;
			if (x < mg - bound) fx = fx - (x - mg + bound) * 0.5;
			if (y > bound - mg) fy = fy - (y - bound + mg) * 0.5;
			if (y < mg - bound) fy = fy - (y - mg + bound) * 0.5;
		}
		else if (boundKind == 2)
		{
			float sd = HeartSd(x, y);
			if (sd > -mg)
			{
				float gx = HeartSd(x + 0.05, y) - HeartSd(x - 0.05, y);
				float gy = HeartSd(x, y + 0.05) - HeartSd(x, y - 0.05);
				float gl = sqrt(gx * gx + gy * gy) + 0.000001;
				float o = (sd + mg) * 0.5 / gl;
				fx = fx - gx * o;
				fy = fy - gy * o;
			}
		}
		float m2 = fx * fx + fy * fy;
		if (m2 > maxMove * maxMove)
		{
			float s = maxMove / sqrt(m2);
			fx = fx * s;
			fy = fy * s;
		}
		qx[i] = x + fx;
		qy[i] = y + fy;
		crowd[i] = cnt;
	}
	for (int i = 0; i < n; i++)
	{
		px[i] = qx[i];
		py[i] = qy[i];
	}
	// growth: random edges with room around them (so the thread grows at its
	// free edge and folds inwards, not crushing what is packed already), and
	// any stretched edge
	int n0 = n;
	int nMax = MAXN;
	if (curly)
		nMax = curlyMax;
	for (int i = 0; i < n0; i++)
	{
		if (n >= nMax)
			break;
		int j = nxt[i];
		float dx = px[j] - px[i];
		float dy = py[j] - py[i];
		int split = 0;
		if (dx * dx + dy * dy > maxEdge * maxEdge)
			split = 1;
		else if (curly)
		{
			// the cord grows everywhere there is a little room; not in a curl
			if (frand(1.0) < growth)
				if (crowd[i] + crowd[j] < 3)
					split = 1;
		}
		else if (frand(1.0) * (1 + crowd[i] + crowd[j]) < growth)
			split = 1;
		if (split)
		{
			int k = n;
			n = n + 1;
			// a hair off the middle, so a straight run can buckle
			px[k] = (px[i] + px[j]) * 0.5 + (frand(0.02) - 0.01);
			py[k] = (py[i] + py[j]) * 0.5 + (frand(0.02) - 0.01);
			float u = pu[j];
			if (u < pu[i] - 0.5) u = u + 1.0;   // across the 1 -> 0 seam
			u = (pu[i] + u) * 0.5;
			if (u >= 1.0) u = u - 1.0;
			pu[k] = u;
			curlS[k] = 0;
			nxt[i] = k;
			prv[k] = i;
			nxt[k] = j;
			prv[j] = k;
		}
	}
	// now and then a new curl where the cord has room
	if (curly)
		if (frand(1.0) < 0.012 * n / 400.0)
		{
			int i = int(frand(n * 1.0));
			if (i >= n) i = n - 1;
			if (crowd[i] <= 1)
				SeedCurl(i);
		}
	stepNo = stepNo + 1;
}

// ---------------------------------------------------------------- drawing
float viewS = 1.0;       // pixels per world unit
float viewX = 0.0;
float viewY = 0.0;

// The path drawn: the thread's points in order, and at each curl a loop
// (a prolate trochoid: the cord runs back, round and on, crossing itself).
void BuildPath()
{
	int i = 0;
	np = 0;
	for (int k = 0; k < n; k++)
	{
		if (curlS[i] == 0 || np + CURLPTS + 1 >= MAXP)
		{
			pathX[np] = px[i];
			pathY[np] = py[i];
			pathU[np] = pu[i];
			np = np + 1;
		}
		else
		{
			int a = prv[i];
			int b = nxt[i];
			float tx = px[b] - px[a];
			float ty = py[b] - py[a];
			float l = sqrt(tx * tx + ty * ty) + 0.000001;
			tx = tx / l;
			ty = ty / l;
			float mx = -ty * curlS[i];
			float my = tx * curlS[i];
			float span = l * 0.3;
			for (int c = 0; c <= CURLPTS; c++)
			{
				float f = 2.0 * PI * c / CURLPTS;
				float along = span * (f - PI) / PI - curlR * sin(f);
				float side = curlR * (1.0 - cos(f));
				pathX[np] = px[i] + tx * along + mx * side;
				pathY[np] = py[i] + ty * along + my * side;
				pathU[np] = pu[i];
				np = np + 1;
			}
		}
		i = nxt[i];
	}
	if (!curly || np * 3 >= MAXP)
		return;
	// curly: three points per segment on a Catmull-Rom spline through the
	// path, so the cord's bends are round at any zoom
	int m = np;
	for (int k = 0; k < m; k++)
	{
		rawX[k] = pathX[k];
		rawY[k] = pathY[k];
		rawU[k] = pathU[k];
	}
	np = 0;
	for (int k = 0; k < m; k++)
	{
		int k0 = (k + m - 1) % m;
		int k2 = (k + 1) % m;
		int k3 = (k + 2) % m;
		for (int e = 0; e < 3; e++)
		{
			float t = e / 3.0;
			float t2 = t * t;
			float t3 = t2 * t;
			float w0 = -0.5 * t3 + t2 - 0.5 * t;
			float w1 = 1.5 * t3 - 2.5 * t2 + 1.0;
			float w2 = -1.5 * t3 + 2.0 * t2 + 0.5 * t;
			float w3 = 0.5 * t3 - 0.5 * t2;
			pathX[np] = w0 * rawX[k0] + w1 * rawX[k] + w2 * rawX[k2] + w3 * rawX[k3];
			pathY[np] = w0 * rawY[k0] + w1 * rawY[k] + w2 * rawY[k2] + w3 * rawY[k3];
			pathU[np] = rawU[k];
			np = np + 1;
		}
	}
}

void Thread(float w, float alpha, float bright)
{
	int m = 0;
	for (int k = 0; k <= np; k++)
	{
		int i = k % np;
		int a = (i + np - 1) % np;
		int b = (i + 1) % np;
		float tx = pathX[b] - pathX[a];
		float ty = pathY[b] - pathY[a];
		float l = sqrt(tx * tx + ty * ty) + 0.000001;
		float ox = -ty / l * w;
		float oy = tx / l * w;
		vtx[m * 2] = pathX[i] + ox;
		vtx[m * 2 + 1] = pathY[i] + oy;
		vtx[m * 2 + 2] = pathX[i] - ox;
		vtx[m * 2 + 3] = pathY[i] - oy;
		float t = 2.0 * PI * pathU[i];
		float r = (pa[0] + pb[0] * cos(t + 2.0 * PI * pd[0])) * bright;
		float g = (pa[1] + pb[1] * cos(t + 2.0 * PI * pd[1])) * bright;
		float bl = (pa[2] + pb[2] * cos(t + 2.0 * PI * pd[2])) * bright;
		for (int e = 0; e < 2; e++)
		{
			int o = (m + e) * 4;
			col[o] = r;
			col[o + 1] = g;
			col[o + 2] = bl;
			col[o + 3] = alpha;
		}
		m = m + 2;
	}
	glwVertexArray(2, vtx);
	glwColorArray(4, col);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, m);
	glwDisableArrays();
}

void Inside(float fade)
{
	// the loop as a fan: each pixel inside is covered an odd number of times
	// (the thread's own points: the curls' loops would punch holes in it)
	fan[0] = 0.0;
	fan[1] = 0.0;
	int i = 0;
	for (int k = 0; k <= n; k++)
	{
		fan[2 + k * 2] = px[i];
		fan[3 + k * 2] = py[i];
		i = nxt[i];
	}
	glClearStencil(0);
	glClear(GL_STENCIL_BUFFER_BIT);
	glEnable(GL_STENCIL_TEST);
	glColorMask(0, 0, 0, 0);
	glStencilMask(1);
	glStencilFunc(GL_ALWAYS, 0, 1);
	glStencilOp(GL_KEEP, GL_KEEP, GL_INVERT);
	glwVertexArray(2, fan);
	glDrawArrays(GL_TRIANGLE_FAN, 0, n + 2);
	glwDisableArrays();
	glColorMask(1, 1, 1, 1);
	glStencilFunc(GL_NOTEQUAL, 0, 1);
	glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	glBegin(GL_QUADS);
	glColor3f(fillCol[0] * fade, fillCol[1] * fade, fillCol[2] * fade);
	glVertex2f(-bound - 3.0, -bound - 3.0);
	glVertex2f(bound + 3.0, -bound - 3.0);
	glColor3f(fillCol[0] * fade * 1.3, fillCol[1] * fade * 1.3, fillCol[2] * fade * 1.3);
	glVertex2f(bound + 3.0, bound + 3.0);
	glVertex2f(-bound - 3.0, bound + 3.0);
	glEnd();
	glDisable(GL_STENCIL_TEST);
}

void Draw(int ww, int wh, float fade)
{
	glViewport(0, 0, ww, wh);
	glClearColor(bgCol[0], bgCol[1], bgCol[2], 1.0);
	glClear(GL_COLOR_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	float half = bound + 1.0;
	float ax = 1.0;
	float ay = 1.0;
	if (ww > wh)
		ax = ww * 1.0 / wh;
	else
		ay = wh * 1.0 / ww;
	glOrtho(-half * ax, half * ax, -half * ay, half * ay, -1.0, 1.0);
	viewS = ww / (2.0 * half * ax);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	// the plate
	float pc = 0.5 * fade;
	glColor3f(bgCol[0] * 0.5 + 0.25 * pc, bgCol[1] * 0.5 + 0.27 * pc, bgCol[2] * 0.5 + 0.3 * pc);
	glLineWidth(1.5);
	if (boundKind == 0)
	{
		glBegin(GL_LINE_LOOP);
		for (int k = 0; k < 180; k++)
			glVertex2f(bound * cos(k * PI / 90.0), bound * sin(k * PI / 90.0));
		glEnd();
	}
	else if (boundKind == 2)
	{
		// the heart's outline: the two straight sides and the two half discs
		float S = HeartScale();
		glBegin(GL_LINE_LOOP);
		glVertex2f(0.0, -0.53 * S);
		for (int k = 0; k <= 40; k++)
		{
			float a = -PI / 4.0 + k * PI / 40.0;
			glVertex2f((0.25 + 0.35355339 * cos(a)) * S, (0.75 + 0.35355339 * sin(a) - 0.53) * S);
		}
		for (int k = 0; k <= 40; k++)
		{
			float a = PI / 4.0 + k * PI / 40.0;
			glVertex2f((-0.25 + 0.35355339 * cos(a)) * S, (0.75 + 0.35355339 * sin(a) - 0.53) * S);
		}
		glEnd();
	}
	else if (boundKind == 1)
	{
		glBegin(GL_LINE_LOOP);
		glVertex2f(-bound, -bound);
		glVertex2f(bound, -bound);
		glVertex2f(bound, bound);
		glVertex2f(-bound, bound);
		glEnd();
	}

	BuildPath();
	if (drawMode == 0)
		Inside(fade);
	glEnable(GL_BLEND);
	if (drawMode == 2)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		Thread(0.75 / viewS, fade, 1.0);
	}
	else
	{
		// a soft glow, then the thread itself
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		if (palette < 3)
			Thread(0.42, 0.18 * fade, 1.0);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		if (curly)
			Thread(0.12, fade, 1.0);
		else
			Thread(0.17, fade, 1.0);
	}
	glDisable(GL_BLEND);
}

// Coral (filled, colours) or curly cord (a white cord, mostly in a heart).
void SetMode(int c)
{
	curly = c;
	if (curly)
	{
		SetPalette(4);
		drawMode = 1;
		growth = 0.0012;
	}
	else
	{
		SetPalette(int(frand(4.0)));
		drawMode = 0;
		growth = 0.004;
	}
}

int main(int argc, pchar* argv)
{
	int ww = 1000;
	int wh = 1000;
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
	int shotAt = -1;     // [w h [n [mode plate]]]: save a picture once there are n points, and quit (testing)
	if (argc >= 4)
	{
		SToken t3[16];
		MakeTokens(t3, argv[3]);
		if (t3[0].IsNumber())
			shotAt = int(t3[0].GetNumber());
	}
	glwMultisample(4);
	if (!glwInit(ww, wh, "Scinc Differential Growth"))
	{
		printf("Cannot open OpenGL window\n");
		return 1;
	}
	seed = glwRandomSeed();
	glEnable(GL_MULTISAMPLE);
	glDisable(GL_DEPTH_TEST);
	SetMode(0);
	if (frand(1.0) < 0.5)
		SetMode(1);
	boundKind = int(frand(3.0));
	if (argc >= 6)
	{
		// testing: [w h n mode plate]
		SToken t5[16];
		MakeTokens(t5, argv[4]);
		SetMode(int(t5[0].GetNumber()));
		MakeTokens(t5, argv[5]);
		boundKind = int(t5[0].GetNumber());
	}
	NewPattern();

	int speed = 2;       // steps per frame
	int paused = 0;
	int fullscreen = 0;
	int saveNext = 0;
	int running = 1;
	int frames = 0;
	double tRate = glwTime();
	double simMs = 0.0;

	while (running && glwPoll())
	{
		double now = glwTime();
		int key = glwGetKey();
		while (key != 0)
		{
			if (key == GLW_KEY_ESC || key == 'q' || key == 'Q')
				running = 0;
			else if (key == 'n' || key == 'N')
				NewPattern();
			else if (key == 'd' || key == 'D')
				drawMode = (drawMode + 1) % 3;
			else if (key == 'c' || key == 'C')
				SetPalette((palette + 1) % 5);
			else if (key == 'b' || key == 'B')
			{
				boundKind = (boundKind + 1) % 4;
				NewPattern();
			}
			else if (key == 'm' || key == 'M')
			{
				SetMode(1 - curly);
				NewPattern();
			}
			else if ((key == '+' || key == '=') && speed < 8)
				speed = speed + 1;
			else if (key == '-' && speed > 1)
				speed = speed - 1;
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
			double t0 = glwTime();
			int nMax = MAXN;
			if (curly)
				nMax = curlyMax;
			if (n < nMax && full == 0)
			{
				// up to speed steps, within about speed * 6 ms
				for (int k = 0; k < speed; k++)
					if ((glwTime() - t0) * 1000.0 < speed * 6.0)
						Step();
				// full once growth stalls: under 1% more points in 400 steps
				if (stepNo - lastStep >= 400)
				{
					if (n < lastN + lastN / 100)
						full = 1;
					lastN = n;
					lastStep = stepNo;
				}
			}
			else
				full = full + 1;
			simMs = simMs + (glwTime() - t0) * 1000.0;
			if (fadeIn < 60)
				fadeIn = fadeIn + 1;
			// admire the finished thread, then fade out and start again
			if (full > 600)
			{
				SetMode(curly);
				boundKind = int(frand(3.0));
				NewPattern();
			}
		}
		float fade = fadeIn / 60.0;
		if (full > 540)
			fade = (600 - full) / 60.0;
		Draw(glwWidth(), glwHeight(), fade);
		if (shotAt > 0 && n >= shotAt)
		{
			glwSaveBMP("differential_growth.bmp");
			printf("%d points, step %d, %.1f ms of simulation per frame\n", n, stepNo, simMs / (frames + 1));
			running = 0;
		}
		if (saveNext)
		{
			if (glwSaveBMP("differential_growth.bmp"))
				printf("saved differential_growth.bmp\n");
			saveNext = 0;
		}
		glwSwap();

		frames = frames + 1;
		if (now - tRate >= 2.0)
		{
			char title[160];
			snprintf(title, 160, "Scinc Differential Growth - %d points, step %d - %.0f fps, simulation %.1f ms",
				n, stepNo, frames / (now - tRate), simMs / frames);
			glwSetTitle(title);
			frames = 0;
			simMs = 0.0;
			tRate = now;
		}
	}
	glwDone();
	return 0;
}
