// soft_stroke.cpp - soft strokes, width(w, h), in a table: w by rows, h by
// columns. See soft_stroke.md.
//
//   cd examples/claude/tests && Scinc soft_stroke.cpp
//   Scinc -js soft_stroke.cpp       # then open soft_stroke.cpp.html
//
// Each cell strokes a sloped line, a curve and a ring with width(w, h).
// The note in the cell is how many canvas strokes the browser page uses
// for one such line: "1 line" when w < 2 or the fade w/max(1, h) < 1 px,
// else the number of nested strokes that build the fade. The VM always
// draws the exact profile; compare the two side by side.

#include <stdio.h>

#define G_SCREEN_WIDTH 1000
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
#define X0 116
#define Y0 52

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

// strokes the browser page (SC_SoftStroke in ScincCRT0.html) uses for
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

void Cell(int r, int c)
{
	float w=ws[r];
	float h=hs[c];
	float x=X0+c*CW;
	float y=Y0+r*CH;
	g.width(w, h);
	g.rgb(1, 1, 1);
	// sloped line
	g.clear();
	g.M(x+14, y+64);
	g.L(x+44, y+20);
	g.fin();
	g.stroke();
	// curve
	g.clear();
	g.M(x+54, y+64);
	g.Q(x+68, y+4, x+84, y+64);
	g.fin();
	g.stroke();
	// ring
	g.clear();
	g.M(x+104, y+30);
	g.C(x+104, y+20, x+90, y+20, x+90, y+30);
	g.C(x+90, y+40, x+104, y+40, x+104, y+30);
	g.close();
	g.fin();
	g.stroke();
	char s[32];
	int n=Strokes(w, h);
	if(n==1)
		snprintf(s, 31, "1 line");
	else
		snprintf(s, 31, "%i lines", n);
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
		stext("width(w, h): w by rows, h by columns; note: strokes the browser page uses per line", 8, 8, 0xffffffff);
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
			for(int c=0;c<NH;c++)
				Cell(r, c);
		}
		Present();
	}
	return 0;
}
