// circles.cpp - g.Circle(x, y, r, w, a, col), the VM's soft ring, in a
// table: r by rows, (w, a) by columns, then overlapping translucent
// circles and a field of small ones as geometry/ophiura draws them.
// See circles.md.
//
//   cd examples/claude/tests && Scinc circles.cpp
//   Scinc -js circles.cpp           # then open circles.cpp.html

#include <stdio.h>

#define G_SCREEN_WIDTH 800
#define G_SCREEN_HEIGHT 600
#define G_SCREEN_SCALE 1
#define G_SCREEN_MODE 1

#include "graphics.h"
#include "../../ws.h"

Graph g;

#define NR 5
#define NC 7
#define CW 96
#define CH 72
#define X0 80
#define Y0 40

float rs[NR];
float cw[NC];
float ca[NC];

int main()
{
	rs[0]=0;rs[1]=4;rs[2]=10;rs[3]=20;rs[4]=26;
	cw[0]=0;  ca[0]=1;
	cw[1]=0;  ca[1]=4;
	cw[2]=1;  ca[2]=1;
	cw[3]=2;  ca[3]=.5;
	cw[4]=3;  ca[4]=3;
	cw[5]=6;  ca[5]=1;
	cw[6]=.5; ca[6]=8;
	for(;;)
	{
		g.rgb(.15, .2, .3);
		g.FillRT();
		stext("Circle(x, y, r, w, a, col): r by rows, (w, a) by columns", 8, 8, 0xffffffff);
		char s[32];
		for(int c=0;c<NC;c++)
		{
			snprintf(s, 31, "w=%g a=%g", cw[c], ca[c]);
			stext(s, X0+c*CW+4, Y0-14, 0xffffff80);
		}
		for(int r=0;r<NR;r++)
		{
			snprintf(s, 31, "r=%g", rs[r]);
			stext(s, 8, Y0+r*CH+30, 0xffffff80);
			for(int c=0;c<NC;c++)
				g.Circle(X0+c*CW+48, Y0+r*CH+34, rs[r], cw[c], ca[c], 0xffffffff);
		}
		// translucent colours over each other, at fractional centres
		int y=Y0+NR*CH+40;
		stext("translucent, overlapping", 8, y-28, 0xffffffff);
		g.Circle(120.3, y, 0, 18, 6, 0x80ff4020);
		g.Circle(150.7, y+6.5, 0, 18, 6, 0x8020ff40);
		g.Circle(135.5, y+30.25, 0, 18, 6, 0x804020ff);
		g.Circle(260, y+10, 14, 2, 3, 0xc0ffffff);
		g.Circle(270, y+14, 14, 2, 3, 0x60000000);
		// small soft dots as ophiura draws them, 2700 a frame there
		stext("ophiura-like dots", 400, y-28, 0xffffffff);
		for(int k=0;k<60;k++)
		{
			float f=k/60.;
			float x=400+k*6.1;
			float yy=y+15+sin(k*.3)*12;
			int c=0xff000000|(int(100+80*sin(f*6))<<16)|(int(100+80*sin(f*5+1))<<8)|int(100+80*sin(f*4+2));
			g.Circle(x, yy, 0, f+1, 2*(f+.5), c);
			g.Circle(x, yy+f*2, 0, 0, 3*f+1, int(0x50*(.5+f))<<24);
			g.Circle(x, yy-f*2.5, 0, .5*f+.5, 1.5, (int(0x80*(.5+f))<<24)|0x00ffffff);
		}
		Present();
	}
	return 0;
}
