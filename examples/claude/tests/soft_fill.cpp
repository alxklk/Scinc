// soft_fill.cpp - soft-edged fills, width(w, h) then fill2(), in a table:
// w by rows, h by columns; the left column is fill1(), which ignores
// width(). See soft_fill.md.
//
//   cd examples/claude/tests && Scinc soft_fill.cpp
//   Scinc -js soft_fill.cpp         # then open soft_fill.cpp.html
//
// Each cell fills a triangle and a ring (two circles: fill2 is even-odd,
// so the inner one is a hole) in white. The note is what the browser page
// draws for one fill2: the edge strokes ("1 line" or "n lines", the same
// rule as stroke) plus one flat fill of the inside.

#include <stdio.h>

#define G_SCREEN_WIDTH 1120
#define G_SCREEN_HEIGHT 840
#define G_SCREEN_SCALE 1
#define G_SCREEN_MODE 1

#include "graphics.h"
#include "../../ws.h"

Graph g;

#define NW 8
#define NH 7
#define CW 120
#define CH 96
#define X0 236
#define Y0 52
#define XF1 116

float ws[NW];
float hs[NH];

int Ceil(float x)
{
	int c=int(x);
	if(c<x)c++;
	return c;
}

float Min(float a, float b)
{
	if(a<b)return a;
	return b;
}

// edge strokes the browser page (SC_SoftStroke in ScincCRT0.html) uses for
// width(w, h) and an opaque colour
int Strokes(float w, float h)
{
	float m=h;
	if(m<1)m=1;
	if((w<2)||(w/m<1))
		return 1;
	float peak=Min(1, h);
	int n=Ceil(w/1.5)+1;
	int n2=Ceil(peak*64)+1;
	if(n2<n)n=n2;
	if(n>48)n=48;
	if(n<1)n=1;
	float prev=0;
	int cnt=0;
	for(int k=0;k<n;k++)
	{
		float d=w*(1-(k+.5)/n);
		float target=Min(1, h*(1-d/w));
		if(target<=prev+.0001)
			continue;
		cnt++;
		prev=target;
		if(prev>=peak-.0001)
			break;
	}
	return cnt;
}

// a circle of radius r as four cubic Beziers
void Circle(float x, float y, float r)
{
	float k=r*.5523;
	g.M(x+r, y);
	g.C(x+r, y+k, x+k, y+r, x, y+r);
	g.C(x-k, y+r, x-r, y+k, x-r, y);
	g.C(x-r, y-k, x-k, y-r, x, y-r);
	g.C(x+k, y-r, x+r, y-k, x+r, y);
	g.close();
}

void Shapes(float x, float y)
{
	g.clear();
	g.M(x+14, y+66);
	g.L(x+36, y+16);
	g.L(x+58, y+66);
	g.close();
	Circle(x+88, y+40, 22);
	Circle(x+88, y+40, 10);
	g.fin();
}

void Cell(int r, int c)
{
	float w=ws[r];
	float h=hs[c];
	float x=X0+c*CW;
	float y=Y0+r*CH;
	g.width(w, h);
	g.rgb(1, 1, 1);
	Shapes(x, y);
	g.fill2();
	char s[32];
	int n=Strokes(w, h);
	if(n==1)
		snprintf(s, 31, "1 line+fill");
	else
		snprintf(s, 31, "%i lines+fill", n);
	int col=0xff80c0ff;
	if(n==1)col=0xffa0a0a0;
	stext(s, int(x)+8, int(y)+80, col);
}

int main()
{
	ws[0]=.5;ws[1]=1;ws[2]=1.5;ws[3]=2;ws[4]=3;ws[5]=5;ws[6]=8;ws[7]=12;
	hs[0]=.25;hs[1]=.5;hs[2]=1;hs[3]=2;hs[4]=4;hs[5]=8;hs[6]=32;
	for(;;)
	{
		g.rgb(.12, .1, .2);
		g.FillRT();
		stext("fill2 with width(w, h): w by rows, h by columns; left: fill1, which ignores width", 8, 8, 0xffffffff);
		stext("note: what the browser page draws for one fill2", 8, 22, 0xffa0a0a0);
		stext("fill1", XF1+8, Y0-16, 0xffffff80);
		char s[32];
		for(int c=0;c<NH;c++)
		{
			snprintf(s, 31, "h=%g", hs[c]);
			stext(s, X0+c*CW+8, Y0-16, 0xffffff80);
		}
		for(int r=0;r<NW;r++)
		{
			snprintf(s, 31, "w=%g", ws[r]);
			stext(s, 8, Y0+r*CH+36, 0xffffff80);
			// fill1 with the same width(): unchanged in every row
			g.width(ws[r], 1);
			g.rgb(1, 1, 1);
			Shapes(XF1, Y0+r*CH);
			g.fill1();
			for(int c=0;c<NH;c++)
				Cell(r, c);
		}
		Present();
	}
	return 0;
}
