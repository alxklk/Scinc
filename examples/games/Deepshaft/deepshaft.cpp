// Deepshaft: a first-person shooter. The mining station at the top of the
// shaft went silent; go down through three levels and clear them out.
//
// A grid raycaster: textured walls, floors and ceilings shaded with distance,
// sliding doors (two of them locked by keys), secret walls, billboard
// creatures that see, chase, shoot and bite, three weapons, pickups, a status
// bar and a map. All pictures are painted by code at start (art.h), all
// sounds are synthesised as they play (sfx.h), the levels are text (levels.h,
// written by maps.py).
//
//   Scinc deepshaft.cpp            a window
//   Scinc -js deepshaft.cpp        a page
//
// Keys: W S or Up Down move, A D strafe (or Alt with Left Right), Left Right
// turn, Shift run, Space or F or the mouse button fire, E or Enter use (doors,
// switches, secret walls), 1 2 3 weapons, Tab or M map, P or Esc pause.
// The mouse turns and looks up and down: it is captured while playing (pause
// to free it). Where it can't be captured, the cursor's movement turns, and
// held at the left or right edge of the window it keeps turning.
//
// The level legend:
//   # X M T Z G   walls: rock, brick, metal, computers, hazard stripes, slime
//   E             the exit switch
//   D R U         a door, a red door, a blue door (open with the key)
//   S Q           secret walls (rock, metal): press Use on them
//   @             the start
//   h c w         creatures: husk (shoots), crawler (bites), brute (cannons)
//   m v a s k     medkit, health vial, bullets, shells, armour
//   r u           red key, blue key
//   2 3           shotgun, rifle
//   o l y         barrel (explodes), lamp, crystal
#include <stdio.h>
#define G_SCREEN_WIDTH 480
#define G_SCREEN_HEIGHT 300
#define G_SCREEN_SCALE 2
#define G_SCREEN_MODE 1
#include "sound.h"
#include "graphics.h"
#include "../../ws.h"
#include "art.h"
#include "sfx.h"
#include "font.h"
#include "levels.h"

Graph g;

#define W 480
#define H 300
#define VH 240          // the 3D view; the status bar below it
#define HORIZ 120
#define PITCHMAX 68     // looking up or down at most 12 degrees: tan(12)*PJ
#define MW 32
#define MC 1024
#define PLANE 0.75      // half the view width at distance 1
#define PJ 320.0        // (W/2)/PLANE: pixels per unit at distance 1

int* scr;
float zb[W];
int shK[NSH];

int rseed=12345;
int Rand()
{
	rseed=(rseed*1103515245+12345)&0x7fffffff;
	return rseed>>8;
}
float Frand()
{
	return (Rand()&65535)/65536.0;
}

// ---------------------------------------------------------------- 2D

void Fill(int x0, int y0, int x1, int y1, int col)
{
	if(x0<0)x0=0;
	if(y0<0)y0=0;
	if(x1>W)x1=W;
	if(y1>H)y1=H;
	for(int y=y0;y<y1;y++)
	{
		int o=y*W;
		for(int x=x0;x<x1;x++)scr[o+x]=col;
	}
}

// k/256 of the brightness left
void Darken(int x0, int y0, int x1, int y1, int k)
{
	for(int y=y0;y<y1;y++)
	{
		int o=y*W;
		for(int x=x0;x<x1;x++)
		{
			int c=scr[o+x];
			scr[o+x]=((((c&0xff00ff)*k)>>8)&0xff00ff)|((((c&0xff00)*k)>>8)&0xff00);
		}
	}
}

void DrawChar(int ch, int x, int y, int sc, int col)
{
	if(ch>='a'&&ch<='z')ch=ch-32;
	if(ch<32||ch>95)ch=32;
	int gi=(ch-32)*7;
	for(int r=0;r<7;r++)
	{
		int bits=fontRows[gi+r]-48;
		if(bits==0)continue;
		for(int c=0;c<5;c++)
		{
			if((bits&(16>>c))==0)continue;
			int x0=x+c*sc;
			int y0=y+r*sc;
			for(int yy=y0;yy<y0+sc;yy++)
			{
				if(yy<0||yy>=H)continue;
				for(int xx=x0;xx<x0+sc;xx++)
				{
					if(xx<0||xx>=W)continue;
					scr[yy*W+xx]=col;
				}
			}
		}
	}
}

int TextW(char* s, int sc)
{
	int n=0;
	while(s[n]!=0)n++;
	return n*6*sc-sc;
}
void Text(char* s, int x, int y, int sc, int col)
{
	int i=0;
	while(s[i]!=0)
	{
		DrawChar(s[i],x+i*6*sc,y,sc,col);
		i++;
	}
}
// with a shadow
void TextS(char* s, int x, int y, int sc, int col)
{
	int d=sc;
	if(d>2)d=2;
	Text(s,x+d,y+d,sc,0x000000);
	Text(s,x,y,sc,col);
}
void TextC(char* s, int cx, int y, int sc, int col)
{
	TextS(s,cx-TextW(s,sc)/2,y,sc,col);
}

// ---------------------------------------------------------------- the level

int cellT[MC];      // wall (or door) texture, -1 for open floor
int cellD[MC];      // 0, or a door: 1 plain, 2 red, 3 blue, 4 secret
float dOpen[MC];    // 0 closed .. 1 open
int dState[MC];     // 0 closed, 1 opening, 2 open, 3 closing
float dTime[MC];
int dAxis[MC];      // 0: the door runs along x (walls left and right), 1: along y
int seen[MC];       // drawn on the map once seen
int flow[MC];       // steps to the player, for the creatures; -1 unreachable
int decor[MC];      // a barrel, lamp or crystal stands here: walk around
int fq[MC];

int level=0;
int floorTex=X_FLOORMETAL;
int ceilTex=X_CEILPANEL;

char* LevelMap(int n)
{
	if(n==0)return L0;
	if(n==1)return L1;
	return L2;
}
char* LevelName(int n)
{
	if(n==0)return L0_NAME;
	if(n==1)return L1_NAME;
	return L2_NAME;
}

int TexOfChar(int ch)
{
	if(ch=='#')return X_ROCK;
	if(ch=='X')return X_BRICK;
	if(ch=='M')return X_METAL;
	if(ch=='T')return X_TECH;
	if(ch=='Z')return X_STRIPE;
	if(ch=='G')return X_SLIME;
	if(ch=='E')return X_EXIT;
	return -1;
}

int Solid(int x, int y)
{
	if(x<0||y<0||x>=MW||y>=MW)return 1;
	int c=y*MW+x;
	if(cellT[c]>=0&&cellD[c]==0)return 1;
	return 0;
}

// can't walk into
int Blocked(int x, int y)
{
	if(x<0||y<0||x>=MW||y>=MW)return 1;
	int c=y*MW+x;
	if(cellD[c]>0)
	{
		if(dOpen[c]<0.95)return 1;
		return 0;
	}
	if(cellT[c]>=0)return 1;
	return 0;
}

// ---------------------------------------------------------------- things

#define MAXE 320
#define K_HUSK 0
#define K_CRAWL 1
#define K_BRUTE 2
#define K_MED 3
#define K_VIAL 4
#define K_BULLETS 5
#define K_SHELLS 6
#define K_ARMOR 7
#define K_REDKEY 8
#define K_BLUEKEY 9
#define K_SHOTGUN 10
#define K_RIFLE 11
#define K_BARREL 12
#define K_LAMP 13
#define K_CRYSTAL 14
#define K_BOLT 15
#define K_BOLT2 16
#define K_SPARK 17
#define K_BLOOD 18
#define K_EXPL 19

#define ST_IDLE 0
#define ST_CHASE 1
#define ST_ATTACK 2
#define ST_PAIN 3
#define ST_DIE 4
#define ST_DEAD 5

int eOn[MAXE];
int eK[MAXE];
float eX[MAXE];
float eY[MAXE];
float eZ[MAXE];       // height of the sprite's bottom above the floor
float eVX[MAXE];
float eVY[MAXE];
int eHp[MAXE];        // health; for shots their damage; for ammo the count
int eSt[MAXE];        // creature state; barrels 1 when about to blow; items 1 when dropped
float eT[MAXE];       // state time
float eCd[MAXE];      // attack cooldown
float eAn[MAXE];      // walk animation
float eLook[MAXE];    // time to the next look at the player
int eSee[MAXE];       // could see the player at the last look
float eFl[MAXE];      // showing the attack frame
int nE=0;

int CrHp(int k)
{
	if(k==K_HUSK)return 30;
	if(k==K_CRAWL)return 50;
	return 180;
}
float CrSpeed(int k)
{
	if(k==K_HUSK)return 1.7;
	if(k==K_CRAWL)return 3.1;
	return 1.4;
}
float CrRad(int k)
{
	if(k==K_HUSK)return 0.28;
	if(k==K_CRAWL)return 0.34;
	return 0.4;
}

float ESize(int k)
{
	if(k==K_HUSK)return 0.95;
	if(k==K_CRAWL)return 0.75;
	if(k==K_BRUTE)return 1.25;
	if(k==K_SHOTGUN||k==K_RIFLE)return 0.6;
	if(k==K_BARREL)return 0.75;
	if(k==K_LAMP)return 1.0;
	if(k==K_CRYSTAL)return 0.9;
	if(k==K_BOLT||k==K_BOLT2)return 0.4;
	if(k==K_SPARK)return 0.3;
	if(k==K_BLOOD)return 0.35;
	if(k==K_EXPL)return 1.3;
	return 0.45;
}

// radius as an obstacle, 0 when one walks through it
float SolidRad(int j)
{
	int k=eK[j];
	if(k<=K_BRUTE)
	{
		if(eSt[j]>=ST_DIE)return 0;
		return CrRad(k);
	}
	if(k==K_BARREL)return 0.3;
	if(k==K_LAMP)return 0.15;
	if(k==K_CRYSTAL)return 0.25;
	return 0;
}

int Spawn(int k, float x, float y)
{
	int i=0;
	while(i<MAXE&&eOn[i]!=0)i++;
	if(i>=MAXE)return -1;
	eOn[i]=1;
	eK[i]=k;
	eX[i]=x;
	eY[i]=y;
	eZ[i]=0;
	eVX[i]=0;
	eVY[i]=0;
	eHp[i]=0;
	eSt[i]=0;
	eT[i]=0;
	eCd[i]=0;
	eAn[i]=Frand()*4;
	eLook[i]=Frand()*0.3;
	eSee[i]=0;
	eFl[i]=0;
	if(k<=K_BRUTE)eHp[i]=CrHp(k);
	if(k==K_BARREL)eHp[i]=20;
	if(k==K_BULLETS)eHp[i]=20;
	if(i>=nE)nE=i+1;
	return i;
}

// ---------------------------------------------------------------- the player

float px=2.5;
float py=2.5;
float ang=0;
float dx=1;
float dy=0;
float plx=0;
float ply=PLANE;
float pitch=0;       // the horizon's shift in pixels, + looking up
int hz=HORIZ;        // the horizon row of the view this frame
int mLastX=0;        // the mouse at the last frame, for mouse look
int mLastY=0;
int mHave=0;         // 0: no last position yet
float mIdleT=0;      // seconds since the mouse last moved
int mCap=0;          // 1 while the mouse is captured
int mHeld=0;         // 1: the button that started or resumed play is still down
int hp=100;
int armor=0;
int bullets=50;
int shells=0;
int own[3];
int curW=0;
int hasRed=0;
int hasBlue=0;
float fireCd=0;
float flashT=0;      // the muzzle flash lights the room
float wpnFire=0;     // the firing frame of the weapon
float hurtT=0;       // red on the screen
float pickT=0;       // gold on the screen
float bobT=0;
float bobAmp=0;
float switchT=0;     // lowering and raising the weapon
int pendingW=-1;
char* msg="";
float msgT=0;
float lockMsgT=0;
float levelTime=0;
int showMap=0;

// what the player had when the level began, to start again after dying
int sHp=100;
int sArmor=0;
int sBullets=50;
int sShells=0;
int sOwn[3];
int sCurW=0;

int kills=0;
int totalKills=0;
int items=0;
int totalItems=0;
int secrets=0;
int totalSecrets=0;
// over the whole game
int gKills=0;
int gTotalKills=0;
int gItems=0;
int gTotalItems=0;
int gSecrets=0;
int gTotalSecrets=0;
float gTime=0;

#define GS_TITLE 0
#define GS_PLAY 1
#define GS_PAUSE 2
#define GS_DEAD 3
#define GS_DONE 4
#define GS_END 5
int gs=GS_TITLE;
#ifdef AUTOTEST
int botLastHp=0;     // for the bot of autotest.h
int botDeaths=0;
#endif
float stateT=0;
float exitT=0;
float dt=0.016;

void SetAngle(float a)
{
	ang=a;
	dx=cos(a);
	dy=sin(a);
	plx=-dy*PLANE;
	ply=dx*PLANE;
}

void Say(char* s)
{
	msg=s;
	msgT=2.5;
}

// a sound from a place: quieter far away, from the side it is on
void SfxAt(int t, float x, float y)
{
	float vx=x-px;
	float vy=y-py;
	float d=sqrt(vx*vx+vy*vy);
	float amp=1.0/(1+d*0.3);
	float pan=0;
	if(d>0.01)pan=(vx*plx+vy*ply)/(d*PLANE);
	Sfx(t,amp,pan);
}

void Snapshot()
{
	sHp=hp;
	sArmor=armor;
	sBullets=bullets;
	sShells=shells;
	for(int i=0;i<3;i++)sOwn[i]=own[i];
	sCurW=curW;
}
void Restore()
{
	hp=sHp;
	armor=sArmor;
	bullets=sBullets;
	shells=sShells;
	for(int i=0;i<3;i++)own[i]=sOwn[i];
	curW=sCurW;
}

int KindOfChar(int ch)
{
	if(ch=='h')return K_HUSK;
	if(ch=='c')return K_CRAWL;
	if(ch=='w')return K_BRUTE;
	if(ch=='m')return K_MED;
	if(ch=='v')return K_VIAL;
	if(ch=='a')return K_BULLETS;
	if(ch=='s')return K_SHELLS;
	if(ch=='k')return K_ARMOR;
	if(ch=='r')return K_REDKEY;
	if(ch=='u')return K_BLUEKEY;
	if(ch=='2')return K_SHOTGUN;
	if(ch=='3')return K_RIFLE;
	if(ch=='o')return K_BARREL;
	if(ch=='l')return K_LAMP;
	if(ch=='y')return K_CRYSTAL;
	return -1;
}

void LoadLevel(int n)
{
	level=n;
	pitch=0;
	char* m=LevelMap(n);
	for(int i=0;i<MAXE;i++)eOn[i]=0;
	nE=0;
	kills=0;
	totalKills=0;
	items=0;
	totalItems=0;
	secrets=0;
	totalSecrets=0;
	for(int i=0;i<MC;i++)
	{
		int ch=m[i];
		cellT[i]=TexOfChar(ch);
		cellD[i]=0;
		dOpen[i]=0;
		dState[i]=0;
		dTime[i]=0;
		dAxis[i]=0;
		seen[i]=0;
		flow[i]=-1;
		decor[i]=0;
		float cx=(i%MW)+0.5;
		float cy=(i/MW)+0.5;
		if(ch=='D')
		{
			cellD[i]=1;
			cellT[i]=X_DOOR;
		}
		if(ch=='R')
		{
			cellD[i]=2;
			cellT[i]=X_DOORRED;
		}
		if(ch=='U')
		{
			cellD[i]=3;
			cellT[i]=X_DOORBLUE;
		}
		if(ch=='S'||ch=='Q')
		{
			cellD[i]=4;
			cellT[i]=X_ROCK;
			if(ch=='Q')cellT[i]=X_METAL;
			totalSecrets++;
		}
		if(ch=='@')
		{
			px=cx;
			py=cy;
		}
		int k=KindOfChar(ch);
		if(k>=0)
		{
			Spawn(k,cx,cy);
			if(k<=K_BRUTE)totalKills++;
			if(k>=K_BARREL)decor[i]=1;
			if(k>=K_MED&&k<=K_RIFLE)totalItems++;
		}
	}
	for(int i=0;i<MC;i++)
	{
		if(cellD[i]==0)continue;
		int x=i%MW;
		int y=i/MW;
		dAxis[i]=1;
		if(Solid(x-1,y)==1&&Solid(x+1,y)==1)dAxis[i]=0;
	}
	// face the longest way out of the start
	int best=0;
	int bl=-1;
	for(int d=0;d<4;d++)
	{
		int sx=1;
		int sy=0;
		if(d==1)
		{
			sx=0;
			sy=1;
		}
		if(d==2)sx=-1;
		if(d==3)
		{
			sx=0;
			sy=-1;
		}
		int x=int(px);
		int y=int(py);
		int l=0;
		while(Blocked(x+sx,y+sy)==0)
		{
			x+=sx;
			y+=sy;
			l++;
		}
		if(l>bl)
		{
			bl=l;
			best=d;
		}
	}
	SetAngle(best*1.5707963);
	floorTex=X_FLOORMETAL;
	ceilTex=X_CEILPANEL;
	if(n==1)floorTex=X_FLOORCONC;
	if(n==2)
	{
		floorTex=X_FLOORROCK;
		ceilTex=X_CEILROCK;
	}
	hasRed=0;
	hasBlue=0;
	levelTime=0;
	exitT=0;
	fireCd=0;
	flashT=0;
	wpnFire=0;
	hurtT=0;
	pickT=0;
	switchT=0;
	pendingW=-1;
	msg=LevelName(n);
	msgT=3;
}

void NewGame()
{
	hp=100;
	armor=0;
	bullets=50;
	shells=0;
	own[0]=1;
	own[1]=0;
	own[2]=0;
	curW=0;
	gKills=0;
	gTotalKills=0;
	gItems=0;
	gTotalItems=0;
	gSecrets=0;
	gTotalSecrets=0;
	gTime=0;
	LoadLevel(0);
	Snapshot();
	gs=GS_PLAY;
	stateT=0;
}

// ---------------------------------------------------------------- rays

// distance along (rx,ry) (a unit vector) to the first wall or closed part
// of a door, at most maxd
float WallDist(float ox, float oy, float rx, float ry, float maxd)
{
	float t=0;
	while(t<maxd)
	{
		float x=ox+rx*t;
		float y=oy+ry*t;
		int cx=int(x);
		int cy=int(y);
		if(cx<0||cy<0||cx>=MW||cy>=MW)return t;
		int c=cy*MW+cx;
		if(cellD[c]>0)
		{
			if(cellD[c]==4&&dOpen[c]<=0)return t;
			// the door panel stands in the middle of its cell
			float tm=-1;
			float f=0;
			if(dAxis[c]==0&&(ry>0.0001||ry<-0.0001))
			{
				tm=(cy+0.5-oy)/ry;
				f=ox+rx*tm-cx;
			}
			if(dAxis[c]==1&&(rx>0.0001||rx<-0.0001))
			{
				tm=(cx+0.5-ox)/rx;
				f=oy+ry*tm-cy;
			}
			if(tm>=t-0.05&&f>=0&&f<1&&f>=dOpen[c])
			{
				if(tm>maxd)return maxd;
				return tm;
			}
		}
		else if(cellT[c]>=0)return t;
		t+=0.03;
	}
	return maxd;
}

int LOS(float ax, float ay, float bx, float by)
{
	float vx=bx-ax;
	float vy=by-ay;
	float d=sqrt(vx*vx+vy*vy);
	if(d<0.01)return 1;
	if(WallDist(ax,ay,vx/d,vy/d,d)>=d)return 1;
	return 0;
}

// ---------------------------------------------------------------- doors

int Occupied(int c)
{
	float x0=c%MW;
	float y0=c/MW;
	if(px+0.26>x0&&px-0.26<x0+1&&py+0.26>y0&&py-0.26<y0+1)return 1;
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0)continue;
		float r=SolidRad(j);
		if(r<=0)continue;
		if(eX[j]+r>x0&&eX[j]-r<x0+1&&eY[j]+r>y0&&eY[j]-r<y0+1)return 1;
	}
	return 0;
}

// byPlayer: say why a locked door does not open, close an open one
int OpenDoor(int c, int byPlayer)
{
	int t=cellD[c];
	float cx=(c%MW)+0.5;
	float cy=(c/MW)+0.5;
	if(t==2&&hasRed==0)
	{
		if(byPlayer==1&&lockMsgT<=0)
		{
			Say("You need the red key");
			Sfx(S_CLICK,0.8,0);
			lockMsgT=1;
		}
		return 0;
	}
	if(t==3&&hasBlue==0)
	{
		if(byPlayer==1&&lockMsgT<=0)
		{
			Say("You need the blue key");
			Sfx(S_CLICK,0.8,0);
			lockMsgT=1;
		}
		return 0;
	}
	if(dState[c]==0||dState[c]==3)
	{
		if(t==4&&dState[c]==0)
		{
			secrets++;
			Say("A secret!");
		}
		dState[c]=1;
		SfxAt(S_DOOR,cx,cy);
		return 1;
	}
	if(byPlayer==1&&dState[c]==2&&t!=4&&Occupied(c)==0)
	{
		dState[c]=3;
		SfxAt(S_DOOR,cx,cy);
	}
	return 0;
}

void UpdateDoors()
{
	for(int c=0;c<MC;c++)
	{
		if(cellD[c]==0)continue;
		int st=dState[c];
		if(st==1)
		{
			dOpen[c]+=dt*1.5;
			if(dOpen[c]>=1)
			{
				dOpen[c]=1;
				dState[c]=2;
				dTime[c]=0;
			}
		}
		else if(st==2)
		{
			if(cellD[c]==4)continue;
			dTime[c]+=dt;
			if(dTime[c]>4.5&&Occupied(c)==0)
			{
				dState[c]=3;
				SfxAt(S_DOOR,(c%MW)+0.5,(c/MW)+0.5);
			}
		}
		else if(st==3)
		{
			if(Occupied(c)==1)dState[c]=1;
			else
			{
				dOpen[c]-=dt*1.5;
				if(dOpen[c]<=0)
				{
					dOpen[c]=0;
					dState[c]=0;
				}
			}
		}
	}
}

// ---------------------------------------------------------------- moving

int HitsWall(float x, float y, float r)
{
	if(Blocked(int(x-r),int(y-r))==1)return 1;
	if(Blocked(int(x+r),int(y-r))==1)return 1;
	if(Blocked(int(x-r),int(y+r))==1)return 1;
	if(Blocked(int(x+r),int(y+r))==1)return 1;
	return 0;
}

// moving from (ox,oy) to (nx,ny) into a solid thing (only moving closer counts)
int HitsThing(float ox, float oy, float nx, float ny, float r, int self)
{
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0||j==self)continue;
		float er=SolidRad(j);
		if(er<=0)continue;
		float ax=nx-eX[j];
		float ay=ny-eY[j];
		float rr=r+er;
		float dn=ax*ax+ay*ay;
		if(dn>=rr*rr)continue;
		float bx=ox-eX[j];
		float by=oy-eY[j];
		if(dn<bx*bx+by*by)return 1;
	}
	return 0;
}

int HitsPlayer(float ox, float oy, float nx, float ny, float r)
{
	float rr=r+0.25;
	float ax=nx-px;
	float ay=ny-py;
	float dn=ax*ax+ay*ay;
	if(dn>=rr*rr)return 0;
	float bx=ox-px;
	float by=oy-py;
	if(dn<bx*bx+by*by)return 1;
	return 0;
}

void MovePlayer(float mx, float my)
{
	float r=0.25;
	float nx=px+mx;
	if(HitsWall(nx,py,r)==0&&HitsThing(px,py,nx,py,r,-1)==0)px=nx;
	float ny=py+my;
	if(HitsWall(px,ny,r)==0&&HitsThing(px,py,px,ny,r,-1)==0)py=ny;
}

void MoveEnt(int i, float mx, float my)
{
	float r=CrRad(eK[i]);
	float nx=eX[i]+mx;
	if(HitsWall(nx,eY[i],r)==0&&HitsThing(eX[i],eY[i],nx,eY[i],r,i)==0&&HitsPlayer(eX[i],eY[i],nx,eY[i],r)==0)eX[i]=nx;
	float ny=eY[i]+my;
	if(HitsWall(eX[i],ny,r)==0&&HitsThing(eX[i],eY[i],eX[i],ny,r,i)==0&&HitsPlayer(eX[i],eY[i],eX[i],ny,r)==0)eY[i]=ny;
}

// ---------------------------------------------------------------- creatures

int CrPass(int c)
{
	if(decor[c]==1)return 0;
	if(cellD[c]==0)
	{
		if(cellT[c]<0)return 1;
		return 0;
	}
	if(cellD[c]==1)return 1;
	if(dOpen[c]>0.5)return 1;
	return 0;
}

// steps from every cell to the player
void Flow()
{
	for(int i=0;i<MC;i++)flow[i]=-1;
	int s=int(py)*MW+int(px);
	flow[s]=0;
	fq[0]=s;
	int head=0;
	int tail=1;
	while(head<tail)
	{
		int c=fq[head];
		head++;
		int x=c%MW;
		int y=c/MW;
		for(int d=0;d<4;d++)
		{
			int nx=x;
			int ny=y;
			if(d==0)nx++;
			if(d==1)nx--;
			if(d==2)ny++;
			if(d==3)ny--;
			if(nx<0||ny<0||nx>=MW||ny>=MW)continue;
			int n=ny*MW+nx;
			if(flow[n]>=0)continue;
			if(CrPass(n)==0)continue;
			flow[n]=flow[c]+1;
			fq[tail]=n;
			tail++;
		}
	}
}

void Alert(int i)
{
	if(eSt[i]!=ST_IDLE)return;
	eSt[i]=ST_CHASE;
	eLook[i]=0;
	SfxAt(S_ALERT,eX[i],eY[i]);
}

// a shot was fired: who hears it wakes
void WakeByShot()
{
	for(int i=0;i<nE;i++)
	{
		if(eOn[i]==0||eK[i]>K_BRUTE||eSt[i]!=ST_IDLE)continue;
		int c=int(eY[i])*MW+int(eX[i]);
		if(flow[c]>=0&&flow[c]<=9)Alert(i);
		else
		{
			float vx=eX[i]-px;
			float vy=eY[i]-py;
			if(vx*vx+vy*vy<400&&LOS(eX[i],eY[i],px,py)==1)Alert(i);
		}
	}
}

void HurtPlayer(int dmg)
{
	if(gs!=GS_PLAY)return;
	int a=dmg/3;
	if(a>armor)a=armor;
	armor-=a;
	dmg-=a;
	hp-=dmg;
#ifdef GOD
	if(hp<=0)
	{
		hp=100;
		botDeaths++;
		botLastHp=hp;
	}
#endif
	hurtT+=dmg/30.0;
	if(hurtT>0.8)hurtT=0.8;
	Sfx(S_HURT,0.7,0);
	if(hp<=0)
	{
		hp=0;
		gs=GS_DEAD;
		stateT=0;
		Sfx(S_DIE,1,0);
	}
}

void Damage(int j, int dmg)
{
	int k=eK[j];
	if(k==K_BARREL)
	{
		eHp[j]-=dmg;
		if(eHp[j]<=0&&eSt[j]==0)
		{
			eSt[j]=1;
			eT[j]=0.12;
		}
		return;
	}
	if(k>K_BRUTE||eSt[j]>=ST_DIE)return;
	eHp[j]-=dmg;
	if(eHp[j]<=0)
	{
		eSt[j]=ST_DIE;
		eT[j]=0;
		kills++;
		SfxAt(S_DIE,eX[j],eY[j]);
		if(k==K_HUSK)
		{
			int d=Spawn(K_BULLETS,eX[j]+0.15,eY[j]+0.1);
			if(d>=0)
			{
				eHp[d]=10;
				eSt[d]=1;
			}
		}
		return;
	}
	if(eSt[j]==ST_IDLE)Alert(j);
	float pc=0.6;
	if(k==K_CRAWL)pc=0.4;
	if(k==K_BRUTE)pc=0.15;
	if(Frand()<pc)
	{
		eSt[j]=ST_PAIN;
		eT[j]=0.22;
		SfxAt(S_PAIN,eX[j],eY[j]);
	}
}

void Explode(float x, float y)
{
	int e=Spawn(K_EXPL,x,y);
	if(e>=0)eZ[e]=-0.1;
	SfxAt(S_EXPLODE,x,y);
	float R=2.6;
	float vx=px-x;
	float vy=py-y;
	float d=sqrt(vx*vx+vy*vy);
	if(d<R&&LOS(x,y,px,py)==1)HurtPlayer(int(70*(1-d/R)));
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0)continue;
		int k=eK[j];
		if(k!=K_BARREL&&k>K_BRUTE)continue;
		vx=eX[j]-x;
		vy=eY[j]-y;
		d=sqrt(vx*vx+vy*vy);
		if(d<R&&LOS(x,y,eX[j],eY[j])==1)
		{
			Damage(j,int(110*(1-d/R)));
			if(k<=K_BRUTE)Alert(j);
		}
	}
}

void FireBolt(int from, int k, float a, int dmg)
{
	int b=Spawn(k,eX[from]+cos(a)*0.45,eY[from]+sin(a)*0.45);
	if(b<0)return;
	float sp=7.0;
	if(k==K_BOLT2)sp=6.0;
	eVX[b]=cos(a)*sp;
	eVY[b]=sin(a)*sp;
	eHp[b]=dmg;
	eZ[b]=0.3;
}

void DoAttack(int i, float d)
{
	int k=eK[i];
	float a=atan2(py-eY[i],px-eX[i]);
	eFl[i]=0.18;
	if(k==K_HUSK)
	{
		FireBolt(i,K_BOLT,a+(Frand()-0.5)*0.12,6+Rand()%8);
		eCd[i]=0.8+Frand()*1.0;
		SfxAt(S_BOLT,eX[i],eY[i]);
	}
	if(k==K_CRAWL)
	{
		if(d<1.25)HurtPlayer(6+Rand()%9);
		eCd[i]=0.55;
		SfxAt(S_BITE,eX[i],eY[i]);
	}
	if(k==K_BRUTE)
	{
		for(int s=-1;s<=1;s++)FireBolt(i,K_BOLT2,a+s*0.14,12+Rand()%10);
		eCd[i]=1.6+Frand();
		SfxAt(S_BRUTE,eX[i],eY[i]);
	}
}

void UpdateCreature(int i)
{
	int k=eK[i];
	int st=eSt[i];
	if(st==ST_DEAD)return;
	if(st==ST_DIE)
	{
		eT[i]+=dt;
		if(eT[i]>0.32)eSt[i]=ST_DEAD;
		return;
	}
	float vx=px-eX[i];
	float vy=py-eY[i];
	float d=sqrt(vx*vx+vy*vy);
	eCd[i]-=dt;
	eLook[i]-=dt;
	eFl[i]-=dt;
	if(st==ST_IDLE)
	{
		if(eLook[i]<=0)
		{
			eLook[i]=0.3;
			if(d<16&&LOS(eX[i],eY[i],px,py)==1)Alert(i);
		}
		return;
	}
	if(gs!=GS_PLAY)return;
	if(st==ST_PAIN)
	{
		eT[i]-=dt;
		if(eT[i]<=0)eSt[i]=ST_CHASE;
		return;
	}
	if(st==ST_ATTACK)
	{
		eT[i]-=dt;
		if(eT[i]<=0)
		{
			DoAttack(i,d);
			eSt[i]=ST_CHASE;
		}
		return;
	}
	if(eLook[i]<=0)
	{
		eLook[i]=0.2+Frand()*0.1;
		eSee[i]=LOS(eX[i],eY[i],px,py);
	}
	if(eCd[i]<=0)
	{
		if(k==K_CRAWL&&d<1.0)
		{
			eSt[i]=ST_ATTACK;
			eT[i]=0.3;
			return;
		}
		if(k==K_HUSK&&eSee[i]==1&&d<14&&Frand()<dt*2.0)
		{
			eSt[i]=ST_ATTACK;
			eT[i]=0.4;
			return;
		}
		if(k==K_BRUTE&&eSee[i]==1&&d<18&&Frand()<dt*1.0)
		{
			eSt[i]=ST_ATTACK;
			eT[i]=0.6;
			return;
		}
	}
	float tx=px;
	float ty=py;
	float stop=0.75;
	if(k==K_HUSK)stop=3.0;
	if(k==K_BRUTE)stop=4.0;
	if(eSee[i]==0)
	{
		// follow the steps down to the player
		stop=0;
		int cx=int(eX[i]);
		int cy=int(eY[i]);
		int c=cy*MW+cx;
		int best=-1;
		int bf=flow[c];
		if(bf<0)bf=10000;
		for(int n4=0;n4<4;n4++)
		{
			int nx=cx;
			int ny=cy;
			if(n4==0)nx++;
			if(n4==1)nx--;
			if(n4==2)ny++;
			if(n4==3)ny--;
			int n=ny*MW+nx;
			if(flow[n]>=0&&flow[n]<bf)
			{
				bf=flow[n];
				best=n;
			}
		}
		if(best<0)return;
		tx=(best%MW)+0.5;
		ty=(best/MW)+0.5;
		if(cellD[best]==1&&dOpen[best]<0.95)OpenDoor(best,0);
	}
	else if(d<stop)return;
	float mx=tx-eX[i];
	float my=ty-eY[i];
	float ml=sqrt(mx*mx+my*my);
	if(ml<0.05)return;
	float sp=CrSpeed(k)*dt;
	MoveEnt(i,mx/ml*sp,my/ml*sp);
	eAn[i]+=dt*CrSpeed(k)*2.2;
}

void UpdateBolt(int i)
{
	eT[i]+=dt;
	if(eT[i]>5)
	{
		eOn[i]=0;
		return;
	}
	float nx=eX[i]+eVX[i]*dt;
	float ny=eY[i]+eVY[i]*dt;
	if(Blocked(int(nx),int(ny))==1)
	{
		eOn[i]=0;
		int s=Spawn(K_SPARK,eX[i],eY[i]);
		if(s>=0)eZ[s]=0.35;
		return;
	}
	eX[i]=nx;
	eY[i]=ny;
	float vx=px-nx;
	float vy=py-ny;
	if(vx*vx+vy*vy<0.16)
	{
		eOn[i]=0;
		HurtPlayer(eHp[i]);
		return;
	}
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0||eK[j]!=K_BARREL)continue;
		vx=eX[j]-nx;
		vy=eY[j]-ny;
		if(vx*vx+vy*vy<0.12)
		{
			eOn[i]=0;
			Damage(j,eHp[i]);
			return;
		}
	}
}

// ---------------------------------------------------------------- weapons

int Ammo(int w)
{
	if(w==1)return shells;
	return bullets;
}

void SelectWeapon(int w)
{
	if(w<0||w>2||own[w]==0||w==curW)return;
	if(switchT>0&&pendingW==w)return;
	pendingW=w;
	switchT=0.3;
	Sfx(S_CLICK,0.5,0);
}

void BestWeapon()
{
	if(own[1]==1&&shells>0)SelectWeapon(1);
	else if(own[2]==1&&bullets>0)SelectWeapon(2);
	else if(bullets>0)SelectWeapon(0);
}

void Shoot(float spread, int dmg)
{
	float a=ang+(Frand()-0.5)*2*spread;
	float rx=cos(a);
	float ry=sin(a);
	float wd=WallDist(px,py,rx,ry,40);
	int best=-1;
	float bt=wd;
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0)continue;
		int k=eK[j];
		float rad=0;
		if(k<=K_BRUTE&&eSt[j]<ST_DIE)rad=CrRad(k)+0.06;
		if(k==K_BARREL)rad=0.3;
		if(rad<=0)continue;
		float vx=eX[j]-px;
		float vy=eY[j]-py;
		float t=vx*rx+vy*ry;
		if(t<=0||t>=bt)continue;
		float pp=vx*ry-vy*rx;
		if(pp<0)pp=-pp;
		if(pp<rad)
		{
			best=j;
			bt=t;
		}
	}
	if(best>=0)
	{
		int fx=K_BLOOD;
		if(eK[best]==K_BARREL)fx=K_SPARK;
		int e=Spawn(fx,px+rx*(bt-0.3),py+ry*(bt-0.3));
		if(e>=0)eZ[e]=0.25+Frand()*0.3;
		Damage(best,dmg);
	}
	else
	{
		int e=Spawn(K_SPARK,px+rx*(wd-0.06),py+ry*(wd-0.06));
		if(e>=0)eZ[e]=0.25+Frand()*0.4;
	}
}

void Fire()
{
	if(fireCd>0||switchT>0)return;
	if(Ammo(curW)<=0)
	{
		Sfx(S_CLICK,0.6,0);
		fireCd=0.3;
		BestWeapon();
		return;
	}
	if(curW==0)
	{
		bullets--;
		Shoot(0.012,8+Rand()%8);
		fireCd=0.36;
		Sfx(S_PISTOL,0.8,0);
	}
	if(curW==1)
	{
		shells--;
		for(int p=0;p<7;p++)Shoot(0.09,5+Rand()%6);
		fireCd=0.85;
		Sfx(S_SHOTGUN,1,0);
	}
	if(curW==2)
	{
		bullets--;
		Shoot(0.035,8+Rand()%6);
		fireCd=0.1;
		Sfx(S_RIFLE,0.6,0);
	}
	flashT=0.07;
	wpnFire=0.09;
	WakeByShot();
}

// ---------------------------------------------------------------- pickups

int TakeItem(int j)
{
	int k=eK[j];
	if(k==K_MED)
	{
		if(hp>=100)return 0;
		hp+=25;
		if(hp>100)hp=100;
		Say("Medkit");
	}
	if(k==K_VIAL)
	{
		if(hp>=150)return 0;
		hp+=15;
		if(hp>150)hp=150;
		Say("Health vial");
	}
	if(k==K_BULLETS)
	{
		if(bullets>=200)return 0;
		bullets+=eHp[j];
		if(bullets>200)bullets=200;
		Say("Bullets");
	}
	if(k==K_SHELLS)
	{
		if(shells>=50)return 0;
		shells+=8;
		if(shells>50)shells=50;
		Say("Shells");
	}
	if(k==K_ARMOR)
	{
		if(armor>=100)return 0;
		armor=100;
		Say("Armour");
	}
	if(k==K_REDKEY)
	{
		hasRed=1;
		Say("The red key");
	}
	if(k==K_BLUEKEY)
	{
		hasBlue=1;
		Say("The blue key");
	}
	if(k==K_SHOTGUN)
	{
		shells+=8;
		if(shells>50)shells=50;
		Say("A shotgun!");
		if(own[1]==0)
		{
			own[1]=1;
			SelectWeapon(1);
		}
	}
	if(k==K_RIFLE)
	{
		bullets+=40;
		if(bullets>200)bullets=200;
		Say("A rifle!");
		if(own[2]==0)
		{
			own[2]=1;
			SelectWeapon(2);
		}
	}
	eOn[j]=0;
	if(eSt[j]==0)items++;
	pickT=0.35;
	if(k==K_SHOTGUN||k==K_RIFLE||k==K_REDKEY||k==K_BLUEKEY)Sfx(S_WEAPON,0.8,0);
	else Sfx(S_PICKUP,0.7,0);
	return 1;
}

void Pickups()
{
	for(int j=0;j<nE;j++)
	{
		if(eOn[j]==0)continue;
		int k=eK[j];
		if(k<K_MED||k>K_RIFLE)continue;
		float vx=eX[j]-px;
		float vy=eY[j]-py;
		if(vx*vx+vy*vy<0.3)TakeItem(j);
	}
}

void Use()
{
	int pc=int(py)*MW+int(px);
	float t=0.2;
	while(t<1.5)
	{
		int cx=int(px+dx*t);
		int cy=int(py+dy*t);
		int c=cy*MW+cx;
		if(c!=pc)
		{
			if(cellD[c]>0)
			{
				OpenDoor(c,1);
				return;
			}
			if(cellT[c]==X_EXIT)
			{
				cellT[c]=X_EXITON;
				Sfx(S_SWITCH,1,0);
				exitT=0.9;
				return;
			}
			if(cellT[c]>=0)return;
		}
		t+=0.05;
	}
}

#ifdef AUTOTEST
#include "autotest.h"
#endif

// ---------------------------------------------------------------- update

int Key2(int a, int b)
{
	if(KeyPressed(a)!=0||KeyPressed(b)!=0)return 1;
	return 0;
}

void PlayerControl()
{
	int alt=KeyPressed(3002);
	float turn=2.6;
	float sp=3.2;
	if(KeyPressed(3004)!=0||KeyPressed(3005)!=0)
	{
		sp=5.4;
		turn=3.4;
	}
	float tr=0;
	if(KeyPressed(4002)!=0&&alt==0)tr-=1.0;
	if(KeyPressed(4003)!=0&&alt==0)tr+=1.0;
	if(tr!=0)SetAngle(ang+tr*turn*dt);
	float fw=0;
	float st=0;
	if(Key2('w','W')==1||KeyPressed(4000)!=0)fw+=1.0;
	if(Key2('s','S')==1||KeyPressed(4001)!=0)fw-=1.0;
	if(Key2('a','A')==1||(alt!=0&&KeyPressed(4002)!=0))st-=1.0;
	if(Key2('d','D')==1||(alt!=0&&KeyPressed(4003)!=0))st+=1.0;
	float mx=dx*fw-dy*st;
	float my=dy*fw+dx*st;
	float ml=sqrt(mx*mx+my*my);
	if(ml>0.01)
	{
		MovePlayer(mx/ml*sp*dt,my/ml*sp*dt);
		bobT+=dt*sp*2.2;
		bobAmp+=dt*4;
		if(bobAmp>1)bobAmp=1;
	}
	else
	{
		bobAmp-=dt*4;
		if(bobAmp<0)bobAmp=0;
	}
	int mxs=0;
	int mys=0;
	int mb=0;
	GetMouseState(mxs,mys,mb);
	int mdx=0;
	int mdy=0;
	if(GetMouseMotion(mdx,mdy)==1)
	{
		// captured: the mouse's movement turns and tilts the view
		mCap=1;
		SetAngle(ang+mdx*0.0025);
		pitch-=mdy*0.7;
		if(pitch>PITCHMAX)pitch=PITCHMAX;
		if(pitch<-PITCHMAX)pitch=-PITCHMAX;
		mHave=0;
	}
	else if(mCap==1)
	{
		gs=GS_PAUSE;   // the capture ended (focus lost, or Esc in the page)
		return;
	}
	else if(SetMouseCapture(1)==1)
	{
		mCap=1;
		mHave=0;
	}
	// not captured, mouse look: the cursor's movement turns and tilts the view; at the
	// left or right edge it keeps turning, until the mouse rests 1.5 s (the
	// cursor may have left the window, and no event says so)
	mIdleT+=dt;
	if(mCap==0&&mHave==1&&(mxs!=mLastX||mys!=mLastY))
	{
		mIdleT=0;
		int ddx=mxs-mLastX;
		int ddy=mys-mLastY;
		if(ddx>-120&&ddx<120&&ddy>-120&&ddy<120)
		{
			SetAngle(ang+ddx*0.0045);
			pitch-=ddy*1.4;
			if(pitch>PITCHMAX)pitch=PITCHMAX;
			if(pitch<-PITCHMAX)pitch=-PITCHMAX;
		}
	}
	if(mCap==0&&mHave==1&&mIdleT<1.5)
	{
		if(mxs<16)SetAngle(ang-(16-mxs)/16.0*turn*dt);
		if(mxs>W-17)SetAngle(ang+(mxs-(W-17))/16.0*turn*dt);
	}
	mLastX=mxs;
	mLastY=mys;
	mHave=1;
	if((mb&1)==0)mHeld=0;
	if(Key2(' ','f')==1||KeyPressed('F')!=0||((mb&1)!=0&&mHeld==0))Fire();
}

void UpdateWorld()
{
	UpdateDoors();
	for(int i=0;i<nE;i++)
	{
		if(eOn[i]==0)continue;
		int k=eK[i];
		if(k<=K_BRUTE)UpdateCreature(i);
		else if(k==K_BOLT||k==K_BOLT2)UpdateBolt(i);
		else if(k>=K_SPARK)
		{
			eT[i]+=dt;
			float life=0.15;
			if(k==K_BLOOD)life=0.3;
			if(k==K_EXPL)life=0.45;
			if(eT[i]>life)eOn[i]=0;
		}
		else if(k==K_BARREL&&eSt[i]==1)
		{
			eT[i]-=dt;
			if(eT[i]<=0)
			{
				eOn[i]=0;
				decor[int(eY[i])*MW+int(eX[i])]=0;
				Explode(eX[i],eY[i]);
			}
		}
	}
}

float flowT=0;

void UpdatePlay()
{
#ifdef AUTOTEST
	BotControl();
#else
	PlayerControl();
#endif
	flowT-=dt;
	if(flowT<=0)
	{
		Flow();
		flowT=0.2;
	}
	UpdateWorld();
	Pickups();
	fireCd-=dt;
	flashT-=dt;
	wpnFire-=dt;
	lockMsgT-=dt;
	if(switchT>0)
	{
		float before=switchT;
		switchT-=dt;
		if(before>0.15&&switchT<=0.15&&pendingW>=0)
		{
			curW=pendingW;
			pendingW=-1;
		}
		if(switchT<0)switchT=0;
	}
	levelTime+=dt;
	if(exitT>0)
	{
		exitT-=dt;
		if(exitT<=0)
		{
			gs=GS_DONE;
			stateT=0;
			gKills+=kills;
			gTotalKills+=totalKills;
			gItems+=items;
			gTotalItems+=totalItems;
			gSecrets+=secrets;
			gTotalSecrets+=totalSecrets;
			gTime+=levelTime;
		}
	}
}

// ---------------------------------------------------------------- drawing the world

int ShadeOf(float d)
{
	int s=int(d*1.25);
	if(s>NSH-1)s=NSH-1;
	return s;
}

void RenderView()
{
	int fl=0;
	if(flashT>0)fl=4;
	float rx0=dx-plx;
	float ry0=dy-ply;
	float rx1=dx+plx;
	float ry1=dy+ply;
	hz=HORIZ+int(pitch);
	// floor and ceiling, row by row
	for(int y=0;y<VH;y++)
	{
		float rowD=(0.5*PJ)/(y-hz+0.5);
		int tex=floorTex;
		if(y<hz)
		{
			rowD=(0.5*PJ)/(hz-y-0.5);
			tex=ceilTex;
		}
		float stx=rowD*(rx1-rx0)/W;
		float sty=rowD*(ry1-ry0)/W;
		float fx=px+rowD*rx0;
		float fy=py+rowD*ry0;
		int s=ShadeOf(rowD)-fl;
		if(s<0)s=0;
		int fb=(tex*NSH+s)*TS*TS;
		int o=y*W;
		int ifx=int(fx*TS*256);
		int ify=int(fy*TS*256);
		int isx=int(stx*TS*256);
		int isy=int(sty*TS*256);
		for(int x=0;x<W;x++)
		{
			int ti=(((ify>>8)&63)<<6)|((ifx>>8)&63);
			scr[o+x]=shd[fb+ti];
			ifx+=isx;
			ify+=isy;
		}
	}
	// walls, column by column
	for(int x=0;x<W;x++)
	{
		float cam=2.0*x/W-1;
		float rdx=dx+plx*cam;
		float rdy=dy+ply*cam;
		int mx=int(px);
		int my=int(py);
		float ddx=1e30;
		float ddy=1e30;
		if(rdx!=0)ddx=1/rdx;
		if(ddx<0)ddx=-ddx;
		if(rdy!=0)ddy=1/rdy;
		if(ddy<0)ddy=-ddy;
		int stepX=1;
		int stepY=1;
		float sdx=(mx+1.0-px)*ddx;
		float sdy=(my+1.0-py)*ddy;
		if(rdx<0)
		{
			stepX=-1;
			sdx=(px-mx)*ddx;
		}
		if(rdy<0)
		{
			stepY=-1;
			sdy=(py-my)*ddy;
		}
		int side=0;
		int t=0;
		int hit=0;
		float pd=30;
		float wx=0;
		int inDoor=0;
		for(int i=0;i<64;i++)
		{
			if(sdx<sdy)
			{
				sdx+=ddx;
				mx+=stepX;
				side=0;
			}
			else
			{
				sdy+=ddy;
				my+=stepY;
				side=1;
			}
			if(mx<0||my<0||mx>=MW||my>=MW)break;
			int c=my*MW+mx;
			seen[c]=1;
			int dk=cellD[c];
			if(dk>0)
			{
				if(dk==4&&dOpen[c]<=0)
				{
					t=cellT[c];
					hit=1;
					break;
				}
				if(dAxis[c]==0&&side==1)
				{
					float d=sdy-ddy*0.5;
					if(d<sdx)
					{
						float f=px+d*rdx-mx;
						if(f>=dOpen[c])
						{
							pd=d;
							wx=f-dOpen[c];
							t=cellT[c];
							hit=2;
							break;
						}
					}
				}
				if(dAxis[c]==1&&side==0)
				{
					float d=sdx-ddx*0.5;
					if(d<sdy)
					{
						float f=py+d*rdy-my;
						if(f>=dOpen[c])
						{
							pd=d;
							wx=f-dOpen[c];
							t=cellT[c];
							hit=2;
							break;
						}
					}
				}
				inDoor=1;
				continue;
			}
			if(cellT[c]>=0)
			{
				t=cellT[c];
				if(inDoor==1)t=X_METAL;   // the door frame
				hit=1;
				break;
			}
			inDoor=0;
		}
		if(hit==1)
		{
			pd=sdy-ddy;
			if(side==0)pd=sdx-ddx;
			wx=py+pd*rdy;
			if(side==1)wx=px+pd*rdx;
			wx=wx-int(wx);
			if(side==0&&rdx>0)wx=1-wx;
			if(side==1&&rdy<0)wx=1-wx;
		}
		if(pd<0.05)pd=0.05;
		zb[x]=pd;
		if(hit==0)continue;
		int tx=int(wx*TS)&63;
		int lh=int(PJ/pd);
		int y0=hz-lh/2;
		int y1=y0+lh;
		int step=int(TS*65536.0/lh);
		int tp=0;
		if(y0<0)
		{
			tp=-y0*step;
			y0=0;
		}
		if(y1>VH)y1=VH;
		int s=ShadeOf(pd)-fl;
		if(side==1)s+=2;
		if(s<0)s=0;
		if(s>NSH-1)s=NSH-1;
		int base=(t*NSH+s)*TS*TS+tx;
		int o=y0*W+x;
		for(int y=y0;y<y1;y++)
		{
			scr[o]=shd[base+((tp>>16)&63)*TS];
			tp+=step;
			o+=W;
		}
	}
}

int CrFrame(int i)
{
	int st=eSt[i];
	if(st==ST_DEAD)return F_DEAD;
	if(st==ST_DIE)
	{
		if(eT[i]<0.16)return F_DIE0;
		return F_DIE1;
	}
	if(st==ST_PAIN)return F_PAIN;
	if(eFl[i]>0)return F_ATTACK;
	if(st==ST_ATTACK&&eK[i]!=K_HUSK)return F_ATTACK;
	if(st==ST_IDLE)return F_WALK0;
	return int(eAn[i])&1;
}

int SpriteOf(int i)
{
	int k=eK[i];
	if(k<=K_BRUTE)return k*7+CrFrame(i);
	if(k<=K_RIFLE)return SP_MED+k-K_MED;
	if(k<=K_CRYSTAL)return SP_BARREL+k-K_BARREL;
	if(k==K_BOLT)return SP_BOLT;
	if(k==K_BOLT2)return SP_BOLT2;
	if(k==K_SPARK)return SP_SPARK;
	if(k==K_BLOOD)return SP_BLOOD;
	int f=int(eT[i]/0.15);
	if(f>2)f=2;
	return SP_EXPL0+f;
}

int vis[MAXE];
float visD[MAXE];

void RenderSprites()
{
	float invDet=1.0/(plx*dy-dx*ply);
	int nv=0;
	for(int i=0;i<nE;i++)
	{
		if(eOn[i]==0)continue;
		float sx=eX[i]-px;
		float sy=eY[i]-py;
		float tY=invDet*(-ply*sx+plx*sy);
		if(tY<0.2)continue;
		// keep sorted, far first
		int j=nv;
		while(j>0&&visD[j-1]<tY)
		{
			vis[j]=vis[j-1];
			visD[j]=visD[j-1];
			j--;
		}
		vis[j]=i;
		visD[j]=tY;
		nv++;
	}
	int fl=0;
	if(flashT>0)fl=4;
	for(int n=0;n<nv;n++)
	{
		int i=vis[n];
		int k=eK[i];
		float sx=eX[i]-px;
		float sy=eY[i]-py;
		float tX=invDet*(dy*sx-dx*sy);
		float tY=visD[n];
		float size=ESize(k);
		int sh=int(size*PJ/tY);
		if(sh<2)continue;
		int scx=int((W/2)*(1+tX/tY));
		int bottom=int(hz+(0.5-eZ[i])*PJ/tY);
		int top=bottom-sh;
		int x0=scx-sh/2;
		int xa=x0;
		int xb=x0+sh;
		if(xa<0)xa=0;
		if(xb>W)xb=W;
		if(xa>=xb)continue;
		int ya=top;
		int yb=bottom;
		if(ya<0)ya=0;
		if(yb>VH)yb=VH;
		if(ya>=yb)continue;
		int s=ShadeOf(tY)-fl;
		if(s<0)s=0;
		int kk=shK[s];
		if(k>=K_BOLT||k==K_LAMP||k==K_CRYSTAL)kk=256;
		int base=SpriteOf(i)*SS*SS;
		int st=SS*65536/sh;
		for(int x=xa;x<xb;x++)
		{
			if(tY>=zb[x])continue;
			int tx=((x-x0)*st)>>16;
			int ty=(ya-top)*st;
			int o=ya*W+x;
			int col=base+tx;
			for(int y=ya;y<yb;y++)
			{
				int c=art[col+(ty>>16)*SS];
				if(c!=0)
				{
					c=c&0xffffff;
					scr[o]=((((c&0xff00ff)*kk)>>8)&0xff00ff)|((((c&0xff00)*kk)>>8)&0xff00);
				}
				ty+=st;
				o+=W;
			}
		}
	}
}

void RenderWeapon()
{
	int fr=curW*2;
	if(wpnFire>0)fr++;
	int bx=int(cos(bobT)*7*bobAmp);
	float sb=sin(bobT);
	if(sb<0)sb=-sb;
	int by=int(sb*6*bobAmp)+10;
	if(switchT>0)
	{
		float u=switchT/0.3;
		if(u>0.5)u=1-u;
		by+=int(u*2*WH);
	}
	if(gs==GS_DEAD)by+=int(stateT*200);
	int x0=W/2-WW/2+bx;
	int y0=VH-WH+by;
	int base=WPN0+fr*WW*WH;
	for(int y=0;y<WH;y++)
	{
		int sy=y0+y;
		if(sy<0||sy>=VH)continue;
		int o=sy*W;
		int ro=base+y*WW;
		for(int x=0;x<WW;x++)
		{
			int c=art[ro+x];
			if(c==0)continue;
			int sx=x0+x;
			if(sx<0||sx>=W)continue;
			scr[o+sx]=c&0xffffff;
		}
	}
}

// red when hurt, gold on a pickup
void Tints()
{
	int kr=int(hurtT*220);
	if(gs==GS_DEAD)kr=150;
	if(kr>170)kr=170;
	int kg=int(pickT*180);
	if(kr<=0&&kg<=0)return;
	if(kr<0)kr=0;
	if(kg<0)kg=0;
	for(int i=0;i<W*VH;i++)
	{
		int c=scr[i];
		int r=(c>>16)&255;
		int gg=(c>>8)&255;
		int b=c&255;
		r=r+(((255-r)*kr)>>8);
		gg=(gg*(256-kr))>>8;
		b=(b*(256-kr))>>8;
		r=r+(((255-r)*kg)>>9);
		gg=gg+(((220-gg)*kg)>>9);
		if(gg<0)gg=0;
		scr[i]=(r<<16)|(gg<<8)|b;
	}
}

// ---------------------------------------------------------------- the status bar and map

void Panel(int x0, int x1)
{
	int y0=VH+5;
	int y1=H-5;
	Fill(x0,y0,x1,y1,0x15171a);
	Fill(x0,y0,x1,y0+1,0x07080a);
	Fill(x0,y0,x0+1,y1,0x07080a);
	Fill(x0,y1-1,x1,y1,0x5a6068);
	Fill(x1-1,y0,x1,y1,0x5a6068);
}

void Number(int v, int cx, int y, int col)
{
	char s[16];
	snprintf(s,16,"%d",v);
	TextC(s,cx,y,3,col);
}

int* hudBg;

void MakeHudBg()
{
	int base=(X_METAL*NSH+6)*TS*TS;
	for(int y=0;y<H-VH;y++)
	{
		int ro=base+((y+8)&63)*TS;
		for(int x=0;x<W;x++)hudBg[y*W+x]=shd[ro+(x&63)];
	}
	for(int x=0;x<W*2;x++)hudBg[x]=0x0a0b0d;
}

void Hud()
{
	memcpy(&scr[VH*W],hudBg,W*(H-VH)*4);
	// ammo
	Panel(6,106);
	char* an="BULLETS";
	if(curW==1)an="SHELLS";
	TextC(an,56,VH+10,1,0xa0a4a8);
	int ac=0xf0d890;
	if(Ammo(curW)==0)ac=0xff5040;
	Number(Ammo(curW),56,VH+24,ac);
	// health
	Panel(112,212);
	TextC("HEALTH",162,VH+10,1,0xa0a4a8);
	int hc=0xf0e0c8;
	if(hp<=25)hc=0xff5040;
	Number(hp,162,VH+24,hc);
	// armour
	Panel(218,318);
	TextC("ARMOUR",268,VH+10,1,0xa0a4a8);
	Number(armor,268,VH+24,0x90e090);
	// keys
	Panel(324,364);
	TextC("KEYS",344,VH+10,1,0xa0a4a8);
	int kc=0x3a2020;
	if(hasRed==1)kc=0xe03020;
	Fill(332,VH+24,356,VH+32,kc);
	kc=0x20243a;
	if(hasBlue==1)kc=0x3060f0;
	Fill(332,VH+38,356,VH+46,kc);
	// weapons and kills
	Panel(370,474);
	for(int w=0;w<3;w++)
	{
		int c=0x3a3c40;
		if(own[w]==1)c=0xb0b4b8;
		if(w==curW)c=0xffd040;
		char d[4];
		snprintf(d,4,"%d",w+1);
		TextS(d,388+w*28,VH+12,2,c);
	}
	char kl[32];
	snprintf(kl,32,"KILLS %d/%d",kills,totalKills);
	TextC(kl,422,VH+38,1,0xa0a4a8);
}

void MiniMap()
{
	int cs=4;
	int ox=W-MW*cs-6;
	int oy=6;
	Darken(ox-2,oy-2,ox+MW*cs+2,oy+MW*cs+2,90);
	for(int c=0;c<MC;c++)
	{
		if(seen[c]==0)continue;
		int x=ox+(c%MW)*cs;
		int y=oy+(c/MW)*cs;
		int col=-1;
		if(cellD[c]==1)col=0xc0b080;
		else if(cellD[c]==2)col=0xe03020;
		else if(cellD[c]==3)col=0x3060f0;
		else if(cellD[c]==4)
		{
			col=0x8a8e96;
			if(dOpen[c]>0)col=0x50ff60;
		}
		else if(cellT[c]==X_EXIT||cellT[c]==X_EXITON)col=0x40e060;
		else if(cellT[c]>=0)
		{
			// only the faces of the rock, not its depth
			int x=c%MW;
			int y=c/MW;
			if(Solid(x-1,y)+Solid(x+1,y)+Solid(x,y-1)+Solid(x,y+1)<4)col=0x8a8e96;
		}
		else col=0x2a2e34;
		if(col<0)continue;
		Fill(x,y,x+cs,y+cs,col);
	}
	int qx=ox+int(px*cs);
	int qy=oy+int(py*cs);
	for(int i=0;i<7;i++)
	{
		int ax=qx+int(dx*i);
		int ay=qy+int(dy*i);
		Fill(ax,ay,ax+1,ay+1,0xffe060);
	}
	Fill(qx-1,qy-1,qx+2,qy+2,0xffe060);
}

void Crosshair()
{
	// on the horizon: shots fly level, so this is where they go
	Fill(W/2-4,hz,W/2-1,hz+1,0xc0c0c0);
	Fill(W/2+2,hz,W/2+5,hz+1,0xc0c0c0);
	Fill(W/2,hz-4,W/2+1,hz-1,0xc0c0c0);
	Fill(W/2,hz+2,W/2+1,hz+5,0xc0c0c0);
}

void DrawGame()
{
	RenderView();
	RenderSprites();
	if(gs!=GS_DONE)RenderWeapon();
	Tints();
	if(gs==GS_PLAY)Crosshair();
	Hud();
	if(showMap==1)MiniMap();
	if(msgT>0)TextS(msg,8,8,1,0xf0e0b0);
}

// ---------------------------------------------------------------- screens

void Line2(char* a, char* b, int y)
{
	TextS(a,W/2-150,y,1,0xd8b070);
	TextS(b,W/2-10,y,1,0xd0d0d0);
}

float titleT=0;

void DrawTitle()
{
	pitch=0;
	SetAngle(0.4+sin(titleT*0.15)*1.2);
	RenderView();
	RenderSprites();
	Darken(0,0,W,VH,110);
	Fill(0,VH,W,H,0x0b0c0e);
	TextC("DEEPSHAFT",W/2,26,6,0xd89a40);
	TextC("THE MINING STATION WENT SILENT. GO DOWN THE SHAFT.",W/2,80,1,0xc8c0b0);
	Line2("W S, UP DOWN","MOVE",112);
	Line2("A D, ALT+ARROWS","STRAFE",124);
	Line2("LEFT RIGHT","TURN",136);
	Line2("SHIFT","RUN",148);
	Line2("SPACE, F, MOUSE","FIRE",160);
	Line2("E, ENTER","OPEN, USE SWITCHES",172);
	Line2("1 2 3","PISTOL, SHOTGUN, RIFLE",184);
	Line2("TAB, M","MAP",196);
	Line2("P, ESC","PAUSE",208);
	TextC("SOME WALLS ARE NOT WHAT THEY SEEM: TRY E ON THEM.",W/2,226,1,0x9a9488);
	if((int(titleT*2)&1)==0)TextC("PRESS ENTER TO START",W/2,256,2,0xffe070);
}

void StatLine(char* name, int a, int b, int y)
{
	char s[40];
	int pc=100;
	if(b>0)pc=a*100/b;
	snprintf(s,40,"%d / %d  (%d%%)",a,b,pc);
	TextS(name,W/2-130,y,2,0xd8b070);
	TextS(s,W/2+10,y,2,0xe8e8e8);
}
void TimeLine(float t, int y)
{
	char s[24];
	int sec=int(t);
	snprintf(s,24,"%d:%02d",sec/60,sec%60);
	TextS("TIME",W/2-130,y,2,0xd8b070);
	TextS(s,W/2+10,y,2,0xe8e8e8);
}

void DrawDone()
{
	DrawGame();
	Darken(0,0,W,VH,70);
	char s[48];
	snprintf(s,48,"%s CLEARED",LevelName(level));
	TextC(s,W/2,36,3,0xffd060);
	StatLine("KILLS",kills,totalKills,90);
	StatLine("ITEMS",items,totalItems,114);
	StatLine("SECRETS",secrets,totalSecrets,138);
	TimeLine(levelTime,162);
	if(stateT>0.6&&(int(stateT*2)&1)==0)TextC("PRESS ENTER TO GO DEEPER",W/2,206,2,0xffe070);
}

void DrawEnd()
{
	Fill(0,0,W,H,0x08090b);
	TextC("THE BOTTOM OF THE SHAFT",W/2,30,3,0xffd060);
	TextC("WHATEVER WAS DOWN HERE IS QUIET NOW.",W/2,66,1,0xc8c0b0);
	TextC("THE LIFT IS RUNNING. TIME TO GO HOME.",W/2,78,1,0xc8c0b0);
	StatLine("KILLS",gKills,gTotalKills,112);
	StatLine("ITEMS",gItems,gTotalItems,136);
	StatLine("SECRETS",gSecrets,gTotalSecrets,160);
	TimeLine(gTime,184);
	if(stateT>1&&(int(stateT*2)&1)==0)TextC("PRESS ENTER",W/2,240,2,0xffe070);
}

void DrawDead()
{
	DrawGame();
	TextC("YOU DIED",W/2,80,5,0xff4030);
	if(stateT>1.0&&(int(stateT*2)&1)==0)TextC("PRESS ENTER TO TRY AGAIN",W/2,140,2,0xffe0d0);
}

// ---------------------------------------------------------------- keys

void KeyDown(int key)
{
	int enter=0;
	if(key==4013||key==' '||key==10||key==13)enter=1;
	if(gs==GS_TITLE)
	{
		if(enter==1)NewGame();
		return;
	}
	if(gs==GS_PLAY)
	{
		if(key=='1')SelectWeapon(0);
		if(key=='2')SelectWeapon(1);
		if(key=='3')SelectWeapon(2);
		if(key==4010||key=='m'||key=='M')showMap=1-showMap;
		if(key=='p'||key=='P'||key==1000)gs=GS_PAUSE;
		if(key=='e'||key=='E'||key==4013||key==10||key==13)Use();
		return;
	}
	if(gs==GS_PAUSE)
	{
		if(key=='p'||key=='P'||key==1000||key==4013)gs=GS_PLAY;
		return;
	}
	if(gs==GS_DEAD)
	{
		if(enter==1&&stateT>1.0)
		{
			Restore();
			LoadLevel(level);
			gs=GS_PLAY;
		}
		return;
	}
	if(gs==GS_DONE)
	{
		if(enter==1&&stateT>0.6)
		{
			if(level+1>=NLEVEL)
			{
				gs=GS_END;
				stateT=0;
				Sfx(S_WEAPON,1,0);
				return;
			}
			LoadLevel(level+1);
			Snapshot();
			gs=GS_PLAY;
		}
		return;
	}
	if(gs==GS_END)
	{
		if(enter==1&&stateT>1)
		{
			LoadLevel(0);
			gs=GS_TITLE;
			titleT=0;
		}
	}
}

// ---------------------------------------------------------------- main

int main()
{
	scr=(int*)malloc(W*H*4);
	tex=(int*)malloc(NTEX*TS*TS*4);
	shd=(int*)malloc(NTEX*NSH*TS*TS*4);
	art=(int*)malloc(ARTSIZE*4);
	for(int i=0;i<W*H;i++)scr[i]=0;
	for(int s=0;s<NSH;s++)
	{
		float k=1.0-s/(NSH*1.0);
		shK[s]=int(k*k*256);
	}
	own[0]=1;
	own[1]=0;
	own[2]=0;
	float t0=Time();
	MakeArt();
	printf("Deepshaft: art made in %.2f s\n",Time()-t0);
	hudBg=(int*)malloc(W*(H-VH)*4);
	MakeHudBg();
	InitSfx();
	LoadLevel(0);
	gs=GS_TITLE;
#ifdef AUTOTEST
	NewGame();
	botLastHp=hp;
	int frame=0;
	printf("The bot plays:\n");
	while(true)
	{
		dt=1.0/60;
		stateT+=dt;
		msgT-=dt;
		hurtT-=dt*1.5;
		if(hurtT<0)hurtT=0;
		pickT-=dt;
		if(gs==GS_PLAY)
		{
			UpdatePlay();
			if(levelTime>600)
			{
				printf("  %s: NOT FINISHED in 10 minutes (kills %d/%d, at %.1f %.1f, angle %.2f, goal %d, red %d, blue %d)\n",LevelName(level),kills,totalKills,px,py,ang,BotGoals(),hasRed,hasBlue);
				printf("    hp %d armour %d bullets %d shells %d; goal cells:",hp,armor,bullets,shells);
				for(int c=0;c<MC;c++)
				{
					if(bflow[c]==0)printf(" %d,%d",c%MW,c/MW);
				}
				printf("; steps from here %d\n",bflow[int(py)*MW+int(px)]);
				int pc=int(py)*MW+int(px);
				for(int n=pc-1;n<=pc+1;n++)printf("    cell %d,%d: steps %d door %d state %d open %.2f wall %d decor %d\n",n%MW,n/MW,bflow[n],cellD[n],dState[n],dOpen[n],cellT[n],decor[n]);
				for(int j=0;j<nE;j++)
				{
					if(eOn[j]==1&&eK[j]>K_BRUTE&&eK[j]<K_BARREL)printf("    item %d at %.2f %.2f\n",eK[j],eX[j],eY[j]);
					if(eOn[j]==1&&eK[j]<=K_BRUTE&&eSt[j]<ST_DIE)printf("    creature %d at %.2f %.2f state %d, sees the player %d, los %d\n",eK[j],eX[j],eY[j],eSt[j],eSee[j],LOS(px,py,eX[j],eY[j]));
				}
				exit(1);
			}
		}
		if(gs==GS_DONE)
		{
			BotReport();
			if(level+1>=NLEVEL)
			{
				int sec=int(gTime);
				printf("all %d levels in %d:%02d, kills %d/%d, items %d/%d, secrets %d/%d\n",NLEVEL,sec/60,sec%60,gKills,gTotalKills,gItems,gTotalItems,gSecrets,gTotalSecrets);
				exit(0);
			}
			LoadLevel(level+1);
			Snapshot();
			gs=GS_PLAY;
			botDamage=0;
			botDeaths=0;
			botLastHp=hp;
		}
		if(gs==GS_DEAD)
		{
			botDeaths++;
			printf("  died in %s at %.1f %.1f after %.0f s\n",LevelName(level),px,py,levelTime);
			Restore();
			LoadLevel(level);
			gs=GS_PLAY;
			botLastHp=hp;
			if(botDeaths>5)
			{
				printf("  %s: too many deaths\n",LevelName(level));
				exit(1);
			}
		}
		frame++;
		if(botWatch==1)
		{
			// in real time, every frame, with sound
			DrawGame();
			PumpSfx();
			g.BitBlt(scr,W,H,0,0);
			Present();
			Wait(1.0/60);
		}
		else if(frame%15==0)
		{
			DrawGame();
			g.BitBlt(scr,W,H,0,0);
			Present();
		}
	}
#endif
	float last=Time();
	int prevMB=0;
	while(true)
	{
		float now=Time();
		dt=now-last;
		last=now;
		if(dt>0.05)dt=0.05;
		if(dt<0.0001)dt=0.0001;
		int key=0;
		int press=0;
		while(GetKeyEvent(key,press)!=0)
		{
			if(press>0)KeyDown(key);
		}
		stateT+=dt;
		msgT-=dt;
		hurtT-=dt*1.5;
		if(hurtT<0)hurtT=0;
		pickT-=dt;
		if(gs==GS_TITLE)
		{
			int mx=0;
			int my=0;
			int mb=0;
			GetMouseState(mx,my,mb);
			if((mb&1)!=0&&(prevMB&1)==0)
			{
				NewGame();
				mHeld=1;
			}
			prevMB=mb;
			titleT+=dt;
			if(gs==GS_TITLE)DrawTitle();
		}
		else if(gs==GS_PLAY)
		{
			UpdatePlay();
			if(gs==GS_DONE)DrawDone();
			else DrawGame();
		}
		else if(gs==GS_PAUSE)
		{
			int mx=0;
			int my=0;
			int mb=0;
			GetMouseState(mx,my,mb);
			if((mb&1)!=0&&(prevMB&1)==0)
			{
				gs=GS_PLAY;
				mHeld=1;
			}
			prevMB=mb;
			DrawGame();
			Darken(0,0,W,VH,120);
			TextC("PAUSED",W/2,100,4,0xffe070);
			TextC("P, ESC OR A CLICK TO GO ON",W/2,140,1,0xc0c0c0);
		}
		else if(gs==GS_DEAD)
		{
			UpdateWorld();
			DrawDead();
		}
		else if(gs==GS_DONE)DrawDone();
		else DrawEnd();
		if(gs!=GS_PLAY)
		{
			mHave=0;   // the cursor's jump meanwhile is no turn
			if(mCap==1)SetMouseCapture(0);
			mCap=0;
		}
		PumpSfx();
		g.BitBlt(scr,W,H,0,0);
		Present();
		float spent=Time()-now;
		if(spent<0.008)Wait(0.008-spent);
	}
	return 0;
}
