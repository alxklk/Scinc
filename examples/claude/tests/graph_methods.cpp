// graph_methods: every method of Graph (graphics.h), drawn into render
// target 0 without a window, in stages; each stage is written to
// gm_<n>.png, the path measurements and render target numbers are printed.
// The same output from two builds (two interpreters, the interpreter and a
// native build) means they draw the same. See graph_methods.md.
#include <stdio.h>
#include "graphics.h"

Graph g;

void Save(int n)
{
	char name[32];
	snprintf(name,32,"gm_%i.png",n);
	g.WriteImage(name,"png","");
}

void Background()
{
	g.t_t(0,0,1,0,0,1);
	g.graduse(-1);
	g.rgba32(0xff203040);
	g.FillRT();
}

// paths: every segment kind, closed and open, filled and stroked
void Paths()
{
	Background();
	g.clear();
	g.M(20,20);g.L(120,30);g.l(-20,80);g.close();
	g.m(130,0);g.C(200,20,260,120,180,110);g.c(-20,-10,-40,-60,-30,-70);g.close();
	g.M(280,20);g.Q(380,20,330,110);g.q(-50,-40,-30,-80);g.close();
	g.M(400,60);g.A(40,25,30,0,1,500,60);g.a(40,25,30,1,0,-100,0);g.close();
	g.fin();
	g.rgb(.9,.6,.2);
	g.fill1();
	g.rgba(1,1,1,.8);
	g.width(3,3);
	g.stroke();

	g.clear();
	g.M(40,200);g.pl(0,80);g.pl(60,80);g.pl(120,80);g.pm(180,40);
	g.next();
	g.M(300,180);g.L(380,260);g.L(460,180);
	g.fin();
	g.gray(.8);
	g.miterlim(4);
	g.width(8,4);
	g.stroke();
	g.miterlim(1);
	g.rgb(.2,.8,.4);
	g.alpha(.6);
	g.width(2,2);
	g.fill2();
	Save(1);
}

// direct drawing and clipping
void Direct()
{
	Background();
	g.Circle(80,80,40,3,1.5,0xffff8000);
	g.Circle(160,80,0,20,4,0x8000ff80);
	g.Rect(220,40,80,60,0xff4080ff);
	g.rgb(1,1,0);
	g.hairline(320,40,420,120);
	g.hairline(320,120.5,420,40.25);
	g.lineH(20,160,200);
	g.lineH(20,170,200,0xffff00ff);
	g.lineV(240,140,80);
	g.lineV(250,140,80,0xff00ffff);
	g.rgba(.5,.5,1,.5);
	g.fillrect(280,140,100,60);
	g.fillrect(300,160,100,60,0x80ff4040);
	g.Clip(440,140,100,100);
	g.Circle(480,180,30,10,2,0xffffffff);
	g.fillrect(500,200,100,100,0xff80ff80);
	g.UnClip();
	g.fillrect(560,300,40,40,0xffffffff);
	Save(2);
}

// gradients: linear and radial, filled, soft filled and stroked
void Gradients()
{
	Background();
	g.graddef(0);
	g.gradstop(0,1,0,0,1);
	g.gradstop(.5,1,1,0,1);
	g.gradstop(1,0,0,1,1);
	g.gradtype(1);
	g.gradmethod(0);
	g.gradend();
	g.graddef(1);
	g.gradstop(0,1,1,1,1);
	g.gradstop(.6,.2,.8,.4,.8);
	g.gradstop(1,0,0,0,0);
	g.gradtype(2);
	g.gradmethod(2);
	g.gradend();

	g.clear();
	g.M(20,20);g.l(200,0);g.l(0,120);g.l(-200,0);g.close();g.fin();
	g.graduse(0);
	g.g_t(20,20,200,0,0,120);
	g.fill1();

	g.clear();
	g.M(240,20);g.l(200,0);g.l(0,120);g.l(-200,0);g.close();g.fin();
	g.graduse(1);
	g.g_0(340,80);
	g.g_x(100,0);
	g.g_y(0,60);
	g.fill2();

	g.clear();
	g.M(40,200);g.C(140,160,240,320,400,220);g.fin();
	g.graduse(0);
	g.g_t(40,200,360,0,0,40);
	g.width(10,10);
	g.stroke();
	g.graduse(-1);
	Save(3);
}

// path transforms
void Transforms()
{
	Background();
	g.rgb(.4,.7,1);
	g.width(2,2);
	for(int i=0;i<6;i++)
	{
		double a=i*0.5;
		g.clear();
		g.t_t(100+i*80,100,cos(a),sin(a),-sin(a),cos(a));
		g.M(-30,-30);g.L(30,-30);g.L(30,30);g.L(-30,30);g.close();g.fin();
		g.stroke();
	}
	g.clear();
	g.t_0(320,300);
	g.t_x(2,0);
	g.t_y(0,.5);
	g.M(-50,-50);g.L(50,-50);g.L(0,50);g.close();g.fin();
	g.fill1();
	g.t_t(0,0,1,0,0,1);
	Save(4);
}

// render targets: one made, drawn into and copied back, a buffer copied in
void RenderTargets()
{
	Background();
	int rt0=g.GetActiveRT();
	int rt=g.CreateRT(100,80);
	g.SetActiveRT(rt);
	printf("rt first %i made %i active %i\n",rt0,rt,g.GetActiveRT());
	g.rgba32(0xff806040);
	g.FillRT();
	g.Circle(50,40,30,4,1,0xffffffff);
	g.SetActiveRT(rt0);
	g.BitBlt(20,20,rt);
	g.BitBlt(200,200,rt);
	g.DeleteRT(rt);
	int buf[64*32];
	for(int i=0;i<32;i++)
		for(int j=0;j<64;j++)
			buf[i*64+j]=0xff000000|(j*4<<16)|(i*8<<8)|128;
	g.BitBlt((void*)buf,64,32,400,40);
	Save(5);
}

// TrueType text as paths
void Text()
{
	Background();
	int f=g.LoadTTFont("../../graphic/TTF/_decterm.ttf");
	printf("font %i\n",f);
	g.VSetFont(f);
	g.clear();
	g.t_t(20,100,.08,0,0,-.08);
	g.VText("Graph VText");
	g.t_t(20,200,.12,0,0,-.12);
	g.VChar('G');
	g.VChar('q');
	g.fin();
	g.rgb(1,.9,.6);
	g.fill1();
	g.t_t(0,0,1,0,0,1);
	Save(6);
}

// lengths and positions along a path, and cutting it
void Measure()
{
	g.clear();
	g.M(0,0);g.L(100,0);g.L(100,50);
	g.next();
	g.M(0,100);g.C(50,50,100,150,150,100);
	g.fin();
	g.calclen();
	printf("shapes %i len %.4f\n",g.getnshapes(),g.getlen());
	for(int s=0;s<g.getnshapes();s++)
		printf("shape %i len %.4f\n",s,g.getshapelen(s));
	double x;
	double y;
	for(int i=0;i<=4;i++)
	{
		int n=g.getpos(i*.25,&x,&y);
		printf("pos %.2f: shape %i at %.4f %.4f\n",i*.25,n,x,y);
		g.getshapepos(i*.25,1,&x,&y);
		printf("shape 1 pos %.2f: %.4f %.4f\n",i*.25,x,y);
	}
	g.cut(.5,0);
	g.calclen();
	printf("cut .5: len %.4f\n",g.getlen());
	Background();
	g.rgb(1,1,1);
	g.width(2,2);
	g.t_t(100,100,1,0,0,1);
	g.stroke();
	g.t_t(0,0,1,0,0,1);
	Save(7);
}

int main()
{
	Paths();
	Direct();
	Gradients();
	Transforms();
	RenderTargets();
	Text();
	Measure();
	g.MpegCreate("gm.mpg");
	for(int i=0;i<3;i++)
		g.MpegWriteFrame(0,0);
	g.MpegDone(0);
	printf("done\n");
	return 0;
}
