// art.h: every picture of Deepshaft, drawn by code when the game starts:
// the wall, floor and ceiling textures (TS x TS), the sprites (creatures in
// all their frames, items, shots, explosions; SS x SS, 0 = transparent) and
// the weapon in the player's hands (WW x WH, idle and firing).
#ifndef ART_H
#define ART_H

#define TS 64
#define NTEX 16
#define NSH 16          // shades: 0 full light .. NSH-1 darkest
#define SS 64
#define WW 160
#define WH 120

// textures
#define X_ROCK 0
#define X_BRICK 1
#define X_METAL 2
#define X_TECH 3
#define X_STRIPE 4
#define X_SLIME 5
#define X_DOOR 6
#define X_DOORRED 7
#define X_DOORBLUE 8
#define X_EXIT 9
#define X_EXITON 10
#define X_FLOORMETAL 11
#define X_CEILPANEL 12
#define X_FLOORCONC 13
#define X_FLOORROCK 14
#define X_CEILROCK 15

// sprites: three creatures with 7 frames each (walk, walk, attack, pain,
// dying, dying, dead), then the rest
#define F_WALK0 0
#define F_WALK1 1
#define F_ATTACK 2
#define F_PAIN 3
#define F_DIE0 4
#define F_DIE1 5
#define F_DEAD 6
#define SP_MED 21
#define SP_VIAL 22
#define SP_BULLETS 23
#define SP_SHELLS 24
#define SP_ARMOR 25
#define SP_REDKEY 26
#define SP_BLUEKEY 27
#define SP_SHOTGUN 28
#define SP_RIFLE 29
#define SP_BARREL 30
#define SP_LAMP 31
#define SP_CRYSTAL 32
#define SP_BOLT 33
#define SP_BOLT2 34
#define SP_SPARK 35
#define SP_BLOOD 36
#define SP_EXPL0 37
#define NSPR 40

int* tex;               // NTEX*TS*TS colours
int* shd;               // NTEX*NSH*TS*TS: each texture in every shade
int* art;               // sprites, then the weapon frames
#define WPN0 163840     // NSPR*SS*SS: where the weapon frames start
#define ARTSIZE 280000  // WPN0 + 6*WW*WH = 279040, and a little

// ---------------------------------------------------------------- colour

int Clamp255(float v)
{
	if(v<0)return 0;
	if(v>255)return 255;
	return int(v);
}
int RGB(float r, float gg, float b)
{
	return (Clamp255(r)<<16)|(Clamp255(gg)<<8)|Clamp255(b);
}
int Mul(int c, float k)
{
	return RGB(((c>>16)&255)*k,((c>>8)&255)*k,(c&255)*k);
}
int Mix(int a, int c, float t)
{
	float r=((a>>16)&255)*(1-t)+((c>>16)&255)*t;
	float gg=((a>>8)&255)*(1-t)+((c>>8)&255)*t;
	float b=(a&255)*(1-t)+(c&255)*t;
	return RGB(r,gg,b);
}

// ---------------------------------------------------------------- noise

int Hash(int x, int y, int s)
{
	int h=x*374761393+y*668265263+s*1274126177;
	h=(h^(h>>13))*1274126177;
	h=h^(h>>16);
	return h&0x7fffffff;
}
float Rnd01(int x, int y, int s)
{
	return (Hash(x,y,s)&1023)/1023.0;
}
// value noise, tiling with period px across and py down
float VN2(float x, float y, int px, int py, int s)
{
	int xi=int(x);
	int yi=int(y);
	float fx=x-xi;
	float fy=y-yi;
	int x0=xi%px;
	int y0=yi%py;
	int x1=(xi+1)%px;
	int y1=(yi+1)%py;
	float a=Rnd01(x0,y0,s);
	float b=Rnd01(x1,y0,s);
	float c=Rnd01(x0,y1,s);
	float d=Rnd01(x1,y1,s);
	fx=fx*fx*(3-2*fx);
	fy=fy*fy*(3-2*fy);
	return a+(b-a)*fx+(c-a)*fy+(a-b-c+d)*fx*fy;
}
float VN(float x, float y, int p, int s)
{
	return VN2(x,y,p,p,s);
}
// a few octaves, tiling over the texture
float Fbm(int x, int y, int s)
{
	float v=VN(x/16.0,y/16.0,4,s)*0.5;
	v+=VN(x/8.0,y/8.0,8,s+1)*0.25;
	v+=VN(x/4.0,y/4.0,16,s+2)*0.15;
	v+=VN(x/2.0,y/2.0,32,s+3)*0.1;
	return v;
}

// ---------------------------------------------------------------- textures

void TPut(int t, int x, int y, int c)
{
	tex[t*TS*TS+y*TS+x]=c;
}
int TGet(int t, int x, int y)
{
	return tex[t*TS*TS+(y&63)*TS+(x&63)];
}

// a metal plate look shared by several textures: panels w x h with bevels
int Plate(int x, int y, int w, int h, int base, float n)
{
	int px=x%w;
	int py=y%h;
	float k=0.8+n*0.35;
	if(px==0||py==0)k=1.25;
	if(px==w-1||py==h-1)k=0.45;
	if(px==1||py==1)k=k*1.08;
	// rivets in the corners
	int rx=px-3;
	int ry=py-3;
	if(rx*rx+ry*ry<=2)k=1.4;
	rx=px-(w-4);
	if(rx*rx+ry*ry<=2)k=1.4;
	ry=py-(h-4);
	if(rx*rx+ry*ry<=2)k=0.6;
	rx=px-3;
	if(rx*rx+ry*ry<=2)k=0.6;
	return Mul(base,k);
}

void MakeTextures()
{
	for(int y=0;y<TS;y++)
	{
		for(int x=0;x<TS;x++)
		{
			float n=Fbm(x,y,1);
			float n2=Fbm(x,y,7);
			// rock: layered browns with dark cracks
			float crack=VN(x/16.0,y/16.0,4,11)*0.65+VN(x/8.0,y/8.0,8,12)*0.35;
			float cr=crack-0.5;
			if(cr<0)cr=-cr;
			int c=RGB(78+n*90,68+n*72,58+n*56);
			if(cr<0.016)c=Mul(c,0.4);
			else if(cr<0.03)c=Mul(c,0.72);
			TPut(X_ROCK,x,y,c);
			// brick: 32x16 bricks, each its own shade, grey mortar
			int row=y/16;
			int bx=(x+row*16)&63;
			int id=Hash(bx/32,row,3)&255;
			float bk=0.75+id/255.0*0.4;
			c=RGB((128+n2*50)*bk,(56+n2*22)*bk,(40+n2*16)*bk);
			if((bx&31)<2||(y&15)<2)c=RGB(92+n*30,88+n*30,80+n*28);
			TPut(X_BRICK,x,y,c);
			// metal: blue-grey plates
			TPut(X_METAL,x,y,Plate(x,y,32,32,RGB(96,106,120),n));
			// tech: a dark computer bank with lights and grilles
			c=Plate(x,y,64,32,RGB(52,60,66),n*0.6);
			if(y>=8&&y<24&&x>=6&&x<58)
			{
				c=RGB(18,22,26);
				if((y&3)!=0&&x>=8&&x<56&&(x&7)<6)
				{
					int on=Hash(x/8,y/4,9)&3;
					if(on==0)c=RGB(40,220,90);
					else if(on==1)c=RGB(230,180,40);
					else c=RGB(30,50,40);
				}
			}
			if(y>=40&&y<58&&x>=6&&x<58)
			{
				c=RGB(30,34,38);
				if((y&2)==0)c=RGB(70,78,84);
			}
			TPut(X_TECH,x,y,c);
			// stripe: metal with a yellow-black hazard band
			c=Plate(x,y,32,32,RGB(90,96,104),n);
			if(y>=20&&y<44)
			{
				if((((x+y)/8)&1)==0)c=RGB(210+n*30,170+n*20,30);
				else c=RGB(24,22,20);
				if(y==20||y==43)c=RGB(40,40,40);
			}
			TPut(X_STRIPE,x,y,c);
			// slime: dark rock running with glowing green
			c=RGB(40+n*50,52+n*56,36+n*36);
			float drip=VN2(x/4.0,y/16.0,16,4,21);
			if(drip>0.72)c=Mix(c,RGB(90,230,60),(drip-0.72)*3);
			if(cr<0.02)c=Mul(c,0.5);
			TPut(X_SLIME,x,y,c);
			// floors and ceilings
			TPut(X_FLOORMETAL,x,y,Plate(x,y,32,32,RGB(84,84,80),n*0.8));
			c=RGB(60,64,70);
			if((x&31)<1||(y&31)<1)c=RGB(30,32,36);
			else if((x&31)>=8&&(x&31)<24&&(y&31)>=10&&(y&31)<22)c=RGB(200,200,170);
			TPut(X_CEILPANEL,x,y,Mul(c,0.85+n*0.3));
			c=RGB(92+n*40,90+n*40,86+n*38);
			if((x&63)==0||(y&63)==0)c=RGB(50,50,50);
			TPut(X_FLOORCONC,x,y,c);
			TPut(X_FLOORROCK,x,y,RGB(62+n2*60,56+n2*50,48+n2*42));
			TPut(X_CEILROCK,x,y,RGB(40+n*40,36+n*34,32+n*30));
		}
	}
	// doors: ribbed plates with a coloured band for the keyed ones
	for(int d=0;d<3;d++)
	{
		int band=RGB(140,140,150);
		if(d==1)band=RGB(210,40,30);
		if(d==2)band=RGB(40,90,230);
		for(int y=0;y<TS;y++)
		{
			for(int x=0;x<TS;x++)
			{
				float n=Fbm(x,y,31);
				int c=Plate(x,y,64,64,RGB(110,104,92),n);
				if(x>=4&&x<60&&(y&7)==0)c=RGB(60,56,50);
				if(x>=4&&x<60&&(y&7)==1)c=RGB(150,144,130);
				if(y>=26&&y<38&&x>=4&&x<60)
				{
					c=band;
					if(y==26||y==37)c=Mul(band,0.5);
				}
				if(x>=48&&x<54&&y>=28&&y<36)c=RGB(40,40,40);
				TPut(X_DOOR+d,x,y,c);
			}
		}
	}
	// the exit switch: a panel with a lever and a lamp, off and on
	for(int e=0;e<2;e++)
	{
		for(int y=0;y<TS;y++)
		{
			for(int x=0;x<TS;x++)
			{
				float n=Fbm(x,y,41);
				int c=Plate(x,y,64,64,RGB(70,74,80),n);
				if(x>=18&&x<46&&y>=14&&y<54)c=RGB(30,30,34);
				if(x>=22&&x<42&&y>=18&&y<50)c=RGB(46,46,50);
				int ly=40;
				if(e==1)ly=20;
				if(x>=29&&x<35&&y>=ly&&y<ly+10)c=RGB(200,200,190);
				if(x>=26&&x<38&&y>=ly-4&&y<ly)c=RGB(200,40,30);
				int lx=x-32;
				int lyy=y-8;
				if(lx*lx+lyy*lyy<=10)
				{
					if(e==0)c=RGB(240,40,30);
					else c=RGB(60,240,80);
				}
				TPut(X_EXIT+e,x,y,c);
			}
		}
	}
	// every texture in every shade
	for(int t=0;t<NTEX;t++)
	{
		for(int s=0;s<NSH;s++)
		{
			float k=1.0-s/(NSH*1.0);
			k=k*k;
			int ib=(t*NSH+s)*TS*TS;
			int tb=t*TS*TS;
			for(int i=0;i<TS*TS;i++)shd[ib+i]=Mul(tex[tb+i],k);
		}
	}
}

// ---------------------------------------------------------------- painter

// drawing onto a canvas in art[]: offset, width, height
int cvO=0;
int cvW=SS;
int cvH=SS;

void Canvas(int o, int w, int h)
{
	cvO=o;
	cvW=w;
	cvH=h;
	for(int i=0;i<w*h;i++)art[o+i]=0;
}

void Put(int x, int y, int c)
{
	if(x<0||y<0||x>=cvW||y>=cvH)return;
	art[cvO+y*cvW+x]=c|0x1000000;
}
int Get(int x, int y)
{
	if(x<0||y<0||x>=cvW||y>=cvH)return 0;
	return art[cvO+y*cvW+x];
}

float Clamp01(float v)
{
	if(v<0)return 0;
	if(v>1)return 1;
	return v;
}

// a shaded ellipsoid, lit from the upper left
void PEll(float cx, float cy, float rx, float ry, int col)
{
	for(int y=int(cy-ry)-1;y<=int(cy+ry)+1;y++)
	{
		for(int x=int(cx-rx)-1;x<=int(cx+rx)+1;x++)
		{
			float nx=(x+0.5-cx)/rx;
			float ny=(y+0.5-cy)/ry;
			float d=nx*nx+ny*ny;
			if(d>1)continue;
			float nz=sqrt(1-d);
			float k=0.3+0.85*Clamp01(-0.45*nx-0.5*ny+0.75*nz);
			Put(x,y,Mul(col,k));
		}
	}
}

// the same, only over what is already drawn (patches on a body)
void PEllOver(float cx, float cy, float rx, float ry, int col)
{
	for(int y=int(cy-ry)-1;y<=int(cy+ry)+1;y++)
	{
		for(int x=int(cx-rx)-1;x<=int(cx+rx)+1;x++)
		{
			if(Get(x,y)==0)continue;
			float nx=(x+0.5-cx)/rx;
			float ny=(y+0.5-cy)/ry;
			float d=nx*nx+ny*ny;
			if(d>1)continue;
			float nz=sqrt(1-d);
			float k=0.3+0.85*Clamp01(-0.45*nx-0.5*ny+0.75*nz);
			Put(x,y,Mul(col,k));
		}
	}
}

// a capsule from (x0,y0) radius r0 to (x1,y1) radius r1, shaded as a tube
void PCap(float x0, float y0, float x1, float y1, float r0, float r1, int col)
{
	float vx=x1-x0;
	float vy=y1-y0;
	float ll=vx*vx+vy*vy;
	if(ll<0.0001)ll=0.0001;
	float rm=r0;
	if(r1>rm)rm=r1;
	int xa=int(x0);
	int xb=int(x1);
	if(xb<xa)
	{
		xa=int(x1);
		xb=int(x0);
	}
	int ya=int(y0);
	int yb=int(y1);
	if(yb<ya)
	{
		ya=int(y1);
		yb=int(y0);
	}
	for(int y=ya-int(rm)-1;y<=yb+int(rm)+1;y++)
	{
		for(int x=xa-int(rm)-1;x<=xb+int(rm)+1;x++)
		{
			float px=x+0.5-x0;
			float py=y+0.5-y0;
			float t=(px*vx+py*vy)/ll;
			t=Clamp01(t);
			float qx=px-vx*t;
			float qy=py-vy*t;
			float r=r0+(r1-r0)*t;
			float d=sqrt(qx*qx+qy*qy);
			if(d>r)continue;
			float nx=qx/r;
			float ny=qy/r;
			float nz=sqrt(Clamp01(1-nx*nx-ny*ny));
			float k=0.3+0.85*Clamp01(-0.45*nx-0.5*ny+0.75*nz);
			Put(x,y,Mul(col,k));
		}
	}
}

// a flat rectangle with a little vertical shading
void PRect(float x0, float y0, float x1, float y1, int col)
{
	for(int y=int(y0);y<int(y1);y++)
	{
		for(int x=int(x0);x<int(x1);x++)
		{
			float k=1.1-0.35*(y-y0)/(y1-y0+0.01);
			if(x==int(x0)||y==int(y0))k=k*1.2;
			if(x==int(x1)-1||y==int(y1)-1)k=k*0.6;
			Put(x,y,Mul(col,k));
		}
	}
}
void PRectOver(float x0, float y0, float x1, float y1, int col)
{
	for(int y=int(y0);y<int(y1);y++)
	{
		for(int x=int(x0);x<int(x1);x++)
		{
			if(Get(x,y)==0)continue;
			Put(x,y,col);
		}
	}
}

// a filled triangle in one colour, shaded by k
void PTri(float ax, float ay, float bx, float by, float cx, float cy, int col)
{
	float x0=ax;
	float x1=ax;
	float y0=ay;
	float y1=ay;
	if(bx<x0)x0=bx;
	if(cx<x0)x0=cx;
	if(bx>x1)x1=bx;
	if(cx>x1)x1=cx;
	if(by<y0)y0=by;
	if(cy<y0)y0=cy;
	if(by>y1)y1=by;
	if(cy>y1)y1=cy;
	float area=(bx-ax)*(cy-ay)-(by-ay)*(cx-ax);
	if(area==0)return;
	for(int y=int(y0);y<=int(y1);y++)
	{
		for(int x=int(x0);x<=int(x1);x++)
		{
			float px=x+0.5;
			float py=y+0.5;
			float w0=((bx-px)*(cy-py)-(by-py)*(cx-px))/area;
			float w1=((cx-px)*(ay-py)-(cy-py)*(ax-px))/area;
			float w2=1-w0-w1;
			if(w0<0||w1<0||w2<0)continue;
			Put(x,y,col);
		}
	}
}
void PQuad(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, int col)
{
	PTri(ax,ay,bx,by,cx,cy,col);
	PTri(ax,ay,cx,cy,dx,dy,col);
}

// light: brightens what is there, and paints a soft halo where nothing is
void PGlow(float cx, float cy, float r, int col)
{
	for(int y=int(cy-r)-1;y<=int(cy+r)+1;y++)
	{
		for(int x=int(cx-r)-1;x<=int(cx+r)+1;x++)
		{
			float dx=x+0.5-cx;
			float dy=y+0.5-cy;
			float d=sqrt(dx*dx+dy*dy)/r;
			if(d>=1)continue;
			float f=(1-d)*(1-d);
			int old=Get(x,y);
			if(old==0)
			{
				if(f<0.25)continue;
				Put(x,y,Mul(col,f*1.3));
				continue;
			}
			int o=old&0xffffff;
			int r2=Clamp255(((o>>16)&255)+((col>>16)&255)*f);
			int g2=Clamp255(((o>>8)&255)+((col>>8)&255)*f);
			int b2=Clamp255((o&255)+(col&255)*f);
			Put(x,y,(r2<<16)|(g2<<8)|b2);
		}
	}
}

// the current canvas tinted towards a colour (pain frames)
void Tint(int col, float t)
{
	for(int i=0;i<cvW*cvH;i++)
	{
		int c=art[cvO+i];
		if(c==0)continue;
		art[cvO+i]=Mix(c&0xffffff,col,t)|0x1000000;
	}
}

// ---------------------------------------------------------------- creatures

#define C_SKIN 0x8a9a74
#define C_SUIT 0xb8682c

// a miner the deep took: orange coveralls, hard hat, a bolt gun
void Husk(int f)
{
	int dx=-3;
	if(f==F_WALK1)dx=3;
	if(f==F_ATTACK)dx=0;
	PEll(25+dx,61,4.5,2.5,0x3a2a1c);
	PEll(39-dx,61,4.5,2.5,0x3a2a1c);
	PCap(28,40,26+dx,60,4,3.5,0x3c4456);
	PCap(36,40,38-dx,60,4,3.5,0x3c4456);
	PCap(24,24,19,40,3.5,3,C_SUIT);
	PEll(19,41,3,3,C_SKIN);
	PEll(32,31,10.5,13,C_SUIT);
	PRectOver(21,27,43,30,0xd8d8a8);
	PRectOver(21,38,43,41,0x302418);
	PEllOver(32,26,3,2,0x606060);
	// the gun arm, reaching out
	PCap(40,24,45,33,3.5,3,C_SUIT);
	PCap(41,34,53,31,3.2,2.6,0x44484e);
	PRect(44,36,48,41,0x2a2c30);
	// head
	PEll(32,15,6,7,C_SKIN);
	PEll(32,19.5,3,1.6,0x3a1c1c);
	PEll(32,9.5,7.5,4.5,0xd8c020);
	PRect(24,11,40,13,0xb09818);
	PEll(32,8,2,1.8,0xfffff0);
	PGlow(29.5,15,2.2,0xff4020);
	PGlow(34.5,15,2.2,0xff4020);
	if(f==F_ATTACK)
	{
		PGlow(55,31,9,0xffd060);
		PGlow(55,31,4,0xffffff);
	}
}

void HuskDead(int f)
{
	if(f==F_DIE0)
	{
		// knocked back, folding
		PCap(26,48,22,62,4,3.5,0x3c4456);
		PCap(36,48,40,62,4,3.5,0x3c4456);
		PEll(32,42,11,11,C_SUIT);
		PEll(38,26,6,6.5,C_SKIN);
		PEll(40,21,7,4,0xd8c020);
		PGlow(30,34,8,0xa01010);
		return;
	}
	PEll(32,61,22,3,0x501010);
	if(f==F_DIE1)
	{
		PEll(30,52,13,8,C_SUIT);
		PEll(44,48,5.5,5,C_SKIN);
		PEll(47,44,6,3.5,0xd8c020);
		PCap(22,56,12,62,3.5,3,0x3c4456);
		return;
	}
	PCap(16,59,6,61,3.5,3,0x3c4456);
	PEll(28,58,13,5,C_SUIT);
	PEll(44,58,5,4,C_SKIN);
	PEll(52,60,5,3,0xd8c020);
	PGlow(30,58,6,0x701010);
}

#define C_CRAWL 0x8a3a7c

// a crawler: a bloated many-legged thing with a mouth
void Crawler(int f)
{
	int a=2;
	if(f==F_WALK1)a=-2;
	if(f==F_ATTACK)a=0;
	PCap(20,48,9+a,63,3,2,0x4a1c40);
	PCap(26,50,20-a,63,3,2,0x4a1c40);
	PCap(38,50,44+a,63,3,2,0x4a1c40);
	PCap(44,48,55-a,63,3,2,0x4a1c40);
	PEll(32,43,19,13,C_CRAWL);
	PEllOver(24,38,4,3,0x6a2a5a);
	PEllOver(40,40,3,2.5,0x6a2a5a);
	PEllOver(33,33,3,2,0x6a2a5a);
	for(int i=0;i<4;i++)PCap(22+i*6,32,21+i*6,26-(i&1)*2,2,0.5,0xc8a0b8);
	float mh=3;
	if(f==F_ATTACK)mh=7;
	PEll(32,50,9.5,mh,0x40081a);
	for(int i=0;i<5;i++)
	{
		float tx=25+i*3.5;
		PTri(tx-1.4,50-mh+0.5,tx+1.4,50-mh+0.5,tx,50-mh+3,0xf0e8d8);
		PTri(tx-1.4,50+mh-0.5,tx+1.4,50+mh-0.5,tx,50+mh-3,0xf0e8d8);
	}
	PGlow(25,39,2.6,0x60ff40);
	PGlow(32,37,2.8,0x60ff40);
	PGlow(39,39,2.6,0x60ff40);
}

void CrawlerDead(int f)
{
	if(f==F_DIE0)
	{
		PEll(32,48,20,10,C_CRAWL);
		PEll(32,52,10,4,0x40081a);
		PGlow(32,44,10,0x40a020);
		return;
	}
	PEll(32,60,24,4,0x2a5010);
	if(f==F_DIE1)
	{
		PEll(32,54,20,7,C_CRAWL);
		PCap(12,58,4,62,2,1.5,0x4a1c40);
		PCap(52,58,60,62,2,1.5,0x4a1c40);
		return;
	}
	PEll(32,58,19,4.5,C_CRAWL);
	PEllOver(26,57,4,2,0x6a2a5a);
	PCap(12,60,3,63,2,1.5,0x4a1c40);
	PCap(52,60,61,63,2,1.5,0x4a1c40);
}

#define C_BRUTE 0x8a3a24

// a brute: a horned hulk with a cannon grown into each arm
void Brute(int f)
{
	int a=2;
	if(f==F_WALK1)a=-2;
	if(f==F_ATTACK)a=0;
	PCap(25,44,23+a,61,6,5,0x5a2416);
	PCap(39,44,41-a,61,6,5,0x5a2416);
	PEll(22+a,62,6,2.5,0x2a1a10);
	PEll(42-a,62,6,2.5,0x2a1a10);
	PEll(32,30,17,16,C_BRUTE);
	PEllOver(32,33,10,9,0xa85a3a);
	PRectOver(15,43,49,46,0x3a2a20);
	PCap(17,20,12,38,6,5,C_BRUTE);
	PCap(47,20,52,38,6,5,C_BRUTE);
	PCap(12,36,12,50,5.5,5,0x505864);
	PCap(52,36,52,50,5.5,5,0x505864);
	PEll(12,51,4,2,0x181818);
	PEll(52,51,4,2,0x181818);
	PEll(32,12,7.5,6.5,0x7a3020);
	PCap(26,9,18,1,2.5,1,0xd8c8a0);
	PCap(38,9,46,1,2.5,1,0xd8c8a0);
	PEll(32,16,4,1.8,0x2a0c08);
	PGlow(29,11,2.4,0xff2010);
	PGlow(35,11,2.4,0xff2010);
	if(f==F_ATTACK)
	{
		PGlow(12,53,9,0x80ff60);
		PGlow(52,53,9,0x80ff60);
	}
}

void BruteDead(int f)
{
	if(f==F_DIE0)
	{
		PCap(24,50,22,62,6,5,0x5a2416);
		PCap(40,50,42,62,6,5,0x5a2416);
		PEll(32,40,17,13,C_BRUTE);
		PEll(26,24,7,6,0x7a3020);
		PCap(20,22,12,14,2.5,1,0xd8c8a0);
		PGlow(36,40,10,0xa01010);
		return;
	}
	PEll(32,61,26,3,0x501010);
	if(f==F_DIE1)
	{
		PEll(32,52,19,9,C_BRUTE);
		PEll(14,50,7,6,0x7a3020);
		PCap(52,54,60,58,5,4,0x505864);
		return;
	}
	PEll(34,57,20,6,C_BRUTE);
	PEll(12,58,7,5,0x7a3020);
	PCap(8,55,2,49,2.5,1,0xd8c8a0);
	PCap(54,59,62,60,5,4,0x505864);
}

void MakeCreature(int type)
{
	int base=type*7;
	for(int f=0;f<3;f++)
	{
		Canvas((base+f)*SS*SS,SS,SS);
		if(type==0)Husk(f);
		if(type==1)Crawler(f);
		if(type==2)Brute(f);
	}
	Canvas((base+F_PAIN)*SS*SS,SS,SS);
	for(int i=0;i<SS*SS;i++)art[cvO+i]=art[base*SS*SS+i];
	Tint(0xff6050,0.45);
	for(int f=F_DIE0;f<=F_DEAD;f++)
	{
		Canvas((base+f)*SS*SS,SS,SS);
		if(type==0)HuskDead(f);
		if(type==1)CrawlerDead(f);
		if(type==2)BruteDead(f);
	}
}

// ---------------------------------------------------------------- items

void Spr(int s)
{
	Canvas(s*SS*SS,SS,SS);
}

void MakeItems()
{
	Spr(SP_MED);
	PRect(10,30,54,63,0xe8e8e0);
	PRect(14,24,50,31,0xd0d0c8);
	PRect(28,38,36,58,0xd02020);
	PRect(22,44,42,52,0xd02020);
	PRect(26,20,38,25,0x606060);

	Spr(SP_VIAL);
	PEll(32,50,11,13,0x3070ff);
	PCap(32,24,32,38,5,5,0x3070ff);
	PRect(27,18,37,24,0x909090);
	PGlow(32,48,14,0x2050c0);

	Spr(SP_BULLETS);
	PRect(12,40,52,63,0x6a5a2a);
	PRectOver(12,48,52,53,0x3a3018);
	for(int i=0;i<5;i++)
	{
		PCap(17+i*7,30,17+i*7,40,3,3,0xd0a040);
		PEll(17+i*7,29,3,3,0xb08060);
	}

	Spr(SP_SHELLS);
	PRect(10,44,54,63,0x3a4a2a);
	for(int i=0;i<4;i++)
	{
		PCap(16+i*10,30,16+i*10,44,4,4,0xc02818);
		PRect(12+i*10,42,21+i*10,46,0xd0a040);
	}

	Spr(SP_ARMOR);
	PEll(32,42,18,20,0x2a7a3a);
	PEll(32,26,9,5,0x1a3a1a);
	PRectOver(14,44,50,48,0x1a4a24);
	PEllOver(25,38,5,9,0x3a9a4a);
	PEllOver(39,38,5,9,0x3a9a4a);

	for(int k=0;k<2;k++)
	{
		int col=0xe03020;
		if(k==1)col=0x3060f0;
		Spr(SP_REDKEY+k);
		PRect(18,34,46,58,0xe0e0d8);
		PRect(18,34,46,42,col);
		PRect(22,48,42,52,0x303030);
		PGlow(32,46,22,col);
	}

	Spr(SP_SHOTGUN);
	PCap(4,50,58,44,3,3,0x3a3a40);
	PCap(4,55,58,49,3,3,0x3a3a40);
	PCap(30,54,48,51,4.5,4.5,0x7a4a24);
	PQuad(4,48,0,62,14,62,16,52,0x6a3a1a);

	Spr(SP_RIFLE);
	PCap(6,48,60,46,3,2.5,0x2a2c30);
	PRect(18,44,44,54,0x3a3e44);
	PRect(30,54,36,63,0x2a2a2a);
	PQuad(6,46,0,60,10,60,18,52,0x3a3e44);

	Spr(SP_BARREL);
	PCap(32,24,32,56,15,15,0x4a7a3a);
	PRectOver(16,28,48,31,0x2a3a20);
	PRectOver(16,49,48,52,0x2a3a20);
	PRectOver(22,36,42,44,0xd0b020);
	PEll(32,24,14,3.5,0x6a9a4a);
	PEll(32,24,8,2,0x204010);

	Spr(SP_LAMP);
	PCap(32,20,32,63,2.5,3.5,0x404448);
	PEll(32,62,10,2,0x303030);
	PEll(32,14,7,8,0xfff0b0);
	PGlow(32,14,14,0xffe080);

	Spr(SP_CRYSTAL);
	PTri(20,63,28,63,22,20,0x40d0e0);
	PTri(26,63,38,63,32,6,0x60f0ff);
	PTri(36,63,46,63,44,28,0x30b0d0);
	PTri(30,63,34,63,30,36,0xa0ffff);
	PGlow(32,40,22,0x206070);

	Spr(SP_BOLT);
	PGlow(32,32,14,0xffa020);
	PGlow(32,32,7,0xffffa0);
	Spr(SP_BOLT2);
	PGlow(32,32,16,0x60ff30);
	PGlow(32,32,8,0xe0ffc0);

	Spr(SP_SPARK);
	PGlow(32,32,10,0xffe080);
	for(int i=0;i<6;i++)
	{
		float a=i*1.047;
		PCap(32,32,32+cos(a)*14,32+sin(a)*14,1.2,0.5,0xfff0a0);
	}
	Spr(SP_BLOOD);
	for(int i=0;i<7;i++)
	{
		float a=i*0.9;
		PEll(32+cos(a)*9,32+sin(a)*9,4,4,0xa01010);
	}
	PEll(32,32,6,6,0xc01818);

	for(int e=0;e<3;e++)
	{
		Spr(SP_EXPL0+e);
		float r=12+e*9;
		PGlow(32,34,r+6,0xff6010);
		PGlow(32,34,r,0xffb030);
		PGlow(32,34,r*0.5,0xffffc0);
		if(e==2)
		{
			PEllOver(26,30,6,5,0x502010);
			PEllOver(38,38,7,5,0x502010);
		}
	}
}

// ---------------------------------------------------------------- weapons

void Wpn(int k)
{
	Canvas(WPN0+k*WW*WH,WW,WH);
}

// the hand, from behind, around a grip at (x, y)
void Hand(float x, float y)
{
	PEll(x,y+6,15,13,0xc89070);
	PCap(x-12,y-2,x-4,y-8,5,4,0xc89070);
	PCap(x+6,y+12,x+20,y+20,10,10,0x4a3a2a);
}

void MakeWeapons()
{
	for(int fire=0;fire<2;fire++)
	{
		// pistol: a stubby slide pointing up the middle
		Wpn(fire);
		PQuad(68,40,92,40,98,104,62,104,0x3a3c42);
		PQuad(72,30,88,30,92,44,68,44,0x4a4e56);
		PRectOver(70,60,90,64,0x202226);
		PEll(80,30,6,3,0x18181a);
		Hand(80,100);
		if(fire==1)
		{
			PGlow(80,22,22,0xffc040);
			PGlow(80,22,10,0xffffff);
		}
		// shotgun: two barrels and a pump
		Wpn(2+fire);
		PQuad(60,30,78,30,80,120,50,120,0x34363c);
		PQuad(82,30,100,30,110,120,80,120,0x34363c);
		PEll(69,30,8,4,0x101012);
		PEll(91,30,8,4,0x101012);
		PQuad(58,66,102,66,112,100,48,100,0x7a4a24);
		PRectOver(52,80,108,83,0x4a2a14);
		Hand(84,108);
		if(fire==1)
		{
			PGlow(80,22,34,0xffa030);
			PGlow(80,22,16,0xffffd0);
		}
		// rifle: a boxy body, a magazine, a long barrel
		Wpn(4+fire);
		PQuad(74,14,86,14,88,60,72,60,0x2a2c30);
		PQuad(62,50,98,50,104,112,56,112,0x3c4048);
		PRectOver(60,70,100,74,0x24262a);
		PQuad(66,84,80,84,76,120,60,120,0x2a2a2a);
		PEll(80,14,5,2.5,0x101012);
		Hand(92,104);
		if(fire==1)
		{
			PGlow(80,8,20,0xffd060);
			PGlow(80,8,8,0xffffff);
		}
	}
}

void MakeArt()
{
	MakeTextures();
	for(int t=0;t<3;t++)MakeCreature(t);
	MakeItems();
	MakeWeapons();
}

#endif
