// Shatterline: a bat-and-ball brick breaker. Keep the ball up with the bat
// on the bottom edge and break every brick of a level; capsules fall from
// broken bricks, drifters come down from the gates in the top wall.
//
//   Scinc shatterline.cpp          a window (480x360, scaled x2)
//   Scinc -js shatterline.cpp      a page
//
// The mouse moves the bat. It is captured while you play (pause to free
// it); where it can't be, the bat follows the cursor. The mouse button
// launches the ball, lets a held ball go and fires the lasers. P or Esc
// pauses, M turns the sound off and on.
//
// Bricks (levels.h): coloured ones break at once, hard ones take two hits,
// steel three, gold never breaks; bombs break the bricks around them,
// capsule bricks always drop a capsule, invisible ones show at the first hit.
// Capsules (catch them with the bat):
//   W wide bat      N narrow bat    G glue: the bat holds the ball
//   M three balls   L lasers        F fireball: through every brick but gold
//   S slower ball   B a barrier under the bat, good for one ball
//   + an extra life X warp to the next level
//
// For tests: -a the computer plays, -l N start at level N, -t no title,
// -f a fixed step of 1/60 s as fast as it runs, -S N -o file.png a picture
// at frame N and stop, -q no sound, -r N the random seed, -v the state
// every second.
#include <stdio.h>
#include <math.h>
#define G_SCREEN_WIDTH 480
#define G_SCREEN_HEIGHT 360
#define G_SCREEN_SCALE 2
#define G_SCREEN_MODE 1
#define NO_GREEDY_EVENT   // the events are read here: keys and clicks
#include "sound.h"
#include "graphics.h"
#include "../../ws.h"
#include "font.h"
#include "levels.h"
#include "sfx.h"
Graph g;

#define W 480
#define H 360
#define HUD 20            // the score bar
#define FL 15             // the field inside the walls: left, right, top
#define FR 465
#define FTOP 32
#define BX0 15            // the brick grid
#define BY0 52
#define BRW 30
#define BRH 13
#define COLS 15
#define NCELL (COLS*LROWS)
#define BAT_Y 340         // the bat's top
#define BAT_H 8
#define BARRIER_Y 354
#define R 3.0             // the ball's radius
#define NB 8              // balls
#define NCAP 6            // capsules
#define NLAS 12           // laser bolts
#define NEN 3             // drifters
#define NPART 400
#define NPOP 8

#define GS_TITLE 0
#define GS_PLAY 1
#define GS_LOST 2
#define GS_CLEAR 3
#define GS_OVER 4
#define GS_PAUSE 5

// brick kinds: 1..8 the colours r o y g c b p w
#define K_HARD 9
#define K_STEEL 10
#define K_GOLD 11
#define K_BOMB 12
#define K_CAPS 13
#define K_INVIS 14

// capsule kinds
#define C_WIDE 0
#define C_NARROW 1
#define C_GLUE 2
#define C_MULTI 3
#define C_LASER 4
#define C_FIRE 5
#define C_SLOW 6
#define C_BARRIER 7
#define C_LIFE 8
#define C_WARP 9
#define NCKIND 10

int* scr;
int* bg;                  // the level's background and walls
int* layer;               // bg with the bricks on it

int brickCol[9]={0,0xffe8413c,0xfff08a2c,0xfff2d43a,0xff53c848,0xff3cc8d8,0xff3f6fe8,0xffa64ee0,0xffe8eef4};
char* capLetter[NCKIND]={"W","N","G","M","L","F","S","B","+","X"};
char* capName[NCKIND]={"WIDE","NARROW","GLUE","MULTIBALL","LASER","FIREBALL","SLOW","BARRIER","EXTRA LIFE","WARP"};
int capCol[NCKIND]={0xff3f9fe8,0xff8a5030,0xff40c060,0xffd8d8e8,0xffe04040,0xfff08a20,0xff40c8c8,0xff7070f0,0xffe060b0,0xffc0a020};
int capWeight[NCKIND]={14,8,10,12,10,6,12,8,3,2};
int bgTop[8]={0xff0a1030,0xff06202a,0xff200a2a,0xff08200f,0xff2a0c08,0xff041a34,0xff16083a,0xff141820};
int bgBot[8]={0xff1a0a28,0xff10102a,0xff0a0a20,0xff0a1420,0xff140818,0xff081028,0xff200818,0xff0a0c14};

// ---- small helpers ----------------------------------------------------------------
int rseed=12345;
float Rnd(){
    rseed=(rseed*1103515245+12345)&0x7fffffff;
    return ((rseed>>8)&0xffff)/65536.0;
}
int FloorI(float v){ int i=int(v); if(v<i) --i; return i; }
float Abs(float v){ return v<0 ? -v : v; }
float Clamp(float v, float lo, float hi){ return v<lo ? lo : v>hi ? hi : v; }
int Len(char* s){ int n=0; while(s[n]!=0) ++n; return n; }

// a mixed k/256 of the way from colour a to colour b
int Mix(int a, int b, int k){
    int ar=(a>>16)&255, ag=(a>>8)&255, ab=a&255;
    int br=(b>>16)&255, bgr=(b>>8)&255, bb=b&255;
    return 0xff000000|((ar+(((br-ar)*k)>>8))<<16)|((ag+(((bgr-ag)*k)>>8))<<8)|(ab+(((bb-ab)*k)>>8));
}

// adds light (each channel 0..255 times k/256) to a pixel
void AddPx(int x, int y, int col, int k){
    if(x<0 || x>=W || y<0 || y>=H) return;
    int i=y*W+x;
    int c=scr[i];
    int r=((c>>16)&255)+((((col>>16)&255)*k)>>8);
    int gg=((c>>8)&255)+((((col>>8)&255)*k)>>8);
    int b=(c&255)+(((col&255)*k)>>8);
    if(r>255) r=255;
    if(gg>255) gg=255;
    if(b>255) b=255;
    scr[i]=0xff000000|(r<<16)|(gg<<8)|b;
}

void BlendPx(int x, int y, int col, int k){
    if(x>=0 && x<W && y>=0 && y<H) scr[y*W+x]=Mix(scr[y*W+x],col,k);
}

void FillB(int* buf, int x, int y, int w, int h, int col){
    for(int yy=y;yy<y+h;++yy){
        if(yy<0 || yy>=H) continue;
        for(int xx=x;xx<x+w;++xx) if(xx>=0 && xx<W) buf[yy*W+xx]=col;
    }
}

void BlendRect(int x, int y, int w, int h, int col, int k){
    for(int yy=y;yy<y+h;++yy){
        if(yy<0 || yy>=H) continue;
        for(int xx=x;xx<x+w;++xx) if(xx>=0 && xx<W) scr[yy*W+xx]=Mix(scr[yy*W+xx],col,k);
    }
}

// a soft disc: solid to radius r, fading over 1 pixel
void Disc(float cx, float cy, float r, int col){
    int x0=FloorI(cx-r-1), x1=FloorI(cx+r+1), y0=FloorI(cy-r-1), y1=FloorI(cy+r+1);
    for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x){
        float dx=x+0.5-cx, dy=y+0.5-cy;
        float d=sqrt(dx*dx+dy*dy);
        if(d<r) BlendPx(x,y,col,256);
        else if(d<r+1) BlendPx(x,y,col,int((r+1-d)*256));
    }
}

// a glow added to the picture, strongest at the centre
void Glow(float cx, float cy, float r, int col, int k){
    int x0=FloorI(cx-r), x1=FloorI(cx+r), y0=FloorI(cy-r), y1=FloorI(cy+r);
    for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x){
        float dx=x+0.5-cx, dy=y+0.5-cy;
        float u=1-(dx*dx+dy*dy)/(r*r);
        if(u>0) AddPx(x,y,col,int(u*u*k));
    }
}

// ---- text -------------------------------------------------------------------------
void DrawCharB(int* buf, int ch, int x, int y, int sc, int col){
    if(ch>='a' && ch<='z') ch=ch-32;
    if(ch<32 || ch>95) ch=32;
    int gi=(ch-32)*7;
    for(int r=0;r<7;++r){
        int bits=fontRows[gi+r]-48;
        if(bits==0) continue;
        for(int c=0;c<5;++c) if((bits&(16>>c))!=0) FillB(buf,x+c*sc,y+r*sc,sc,sc,col);
    }
}

int TextW(char* s, int sc){ return Len(s)*6*sc-sc; }

void Text(char* s, int x, int y, int sc, int col){
    for(int i=0;s[i]!=0;++i) DrawCharB(scr,s[i],x+i*6*sc,y,sc,col);
}

// with a shadow under it
void TextS(char* s, int x, int y, int sc, int col){
    Text(s,x+sc,y+sc,sc,0xff000000);
    Text(s,x,y,sc,col);
}

void TextC(char* s, int cx, int y, int sc, int col){ TextS(s,cx-TextW(s,sc)/2,y,sc,col); }

// ---- the game's state ---------------------------------------------------------------
int gs=GS_TITLE;
float stateT=0;
int score=0, hiScore=0, lives=3, level=0, left=0, combo=0, nextLife=20000;
float batX=240, batW=52, batTarget=52, batStun=0;
float tGlue=0, tLaser=0, tFire=0, tSlow=0;
int barrier=0;
float baseSp=250, ballSp=250;
float laserCool=0, enemyT=8, shake=0, msgT=0;
int demo=0;               // the title's game: the computer plays, no sound
int bot=0;                // -a
float botOff=0;           // where on the bat the computer takes the ball
int noSave=0;

int bk[NCELL];            // brick kind, 0 none
int bhp[NCELL];
int bvis[NCELL];          // invisible bricks: shown
float bflash[NCELL];

int bOn[NB];
float bx[NB], by[NB], bvx[NB], bvy[NB];
int bStuck[NB];
float bOff[NB];           // where on the bat a held ball sits
float bHeldT[NB];

int cOn[NCAP];
int cKind[NCAP];
float cx[NCAP], cy[NCAP];

int lOn[NLAS];
float lx[NLAS], ly[NLAS];

int eOn[NEN];
float ex[NEN], ey[NEN], eph[NEN], evx[NEN];
float gateT[2];

int pOn[NPART];
float ppx[NPART], ppy[NPART], pvx[NPART], pvy[NPART], pLife[NPART], pDecay[NPART];
int pCol[NPART];
int pNext=0;

float puX[NPOP], puY[NPOP], puT[NPOP];
char puS[NPOP*24];
int puCol[NPOP];
int puNext=0;

void Sound(int t, float f, float amp, float x){
    if(demo==0) Sfx(t,f,amp,(x-240)/240.0);
}

// ---- background, walls and bricks ---------------------------------------------------
void BuildBg(){
    int pal=level%8;
    for(int y=0;y<H;++y){
        int row=Mix(bgTop[pal],bgBot[pal],y*256/H);
        int lit=Mix(row,0xffffffff,14);
        for(int x=0;x<W;++x){
            // a faint lattice of diagonal lines
            int a=(x+y*2)%36, b=(x-y*2+3600)%36;
            bg[y*W+x]=a==0 || b==0 ? lit : row;
        }
    }
    // the walls: brushed metal with a lit inner edge
    for(int y=HUD;y<H;++y) for(int x=0;x<W;++x){
        int inL=x<FL, inR=x>=FR, inT=y<FTOP;
        if(!(inL || inR || inT)) continue;
        int d=inL ? x : inR ? W-1-x : 99;
        int dt=y-HUD;
        int v=70+((x*7+y*13)%9);
        if(inT && !(inL || inR)) v=v+(dt<2 ? 50 : 0)-(dt>FTOP-HUD-3 ? 30 : 0);
        else v=v+(d<2 ? 50 : 0)-(d>FL-3 ? 30 : 0);
        bg[y*W+x]=0xff000000|((v-8)<<16)|(v<<8)|(v+14);
    }
    // rivets
    for(int y=HUD+30;y<H;y+=40){
        FillB(bg,6,y,3,3,0xff30343c); FillB(bg,6,y,2,2,0xffb0b8c4);
        FillB(bg,W-9,y,3,3,0xff30343c); FillB(bg,W-9,y,2,2,0xffb0b8c4);
    }
    // the two gates in the top wall
    for(int k=0;k<2;++k){
        int gx=k==0 ? 120 : 360;
        FillB(bg,gx-16,HUD+2,32,FTOP-HUD-2,0xff101218);
        FillB(bg,gx-15,HUD+3,30,1,0xff3a404c);
        for(int s=0;s<5;++s) FillB(bg,gx-14+s*6,HUD+4,3,FTOP-HUD-4,0xff4a2830);
    }
    // the score bar
    FillB(bg,0,0,W,HUD,0xff07080c);
    FillB(bg,0,HUD-1,W,1,0xff2a3040);
}

int BrickBase(int k, int hp){
    if(k>=1 && k<=8) return brickCol[k];
    if(k==K_HARD) return hp>=2 ? 0xff7a8aa8 : 0xff5c6680;
    if(k==K_STEEL) return hp>=3 ? 0xffc0c8d4 : hp==2 ? 0xffa0a8b6 : 0xff80889a;
    if(k==K_GOLD) return 0xffd8a830;
    if(k==K_BOMB) return 0xff8c1c1c;
    if(k==K_CAPS) return 0xffc83898;
    return 0xffa8d8f0;    // an invisible one, shown
}

// draws the brick of cell c into the layer (or its background if none)
void DrawCell(int c){
    int x0=BX0+(c%COLS)*BRW, y0=BY0+(c/COLS)*BRH;
    for(int y=y0;y<y0+BRH;++y) for(int x=x0;x<x0+BRW;++x) layer[y*W+x]=bg[y*W+x];
    int k=bk[c];
    if(k==0 || (k==K_INVIS && bvis[c]==0)) return;
    int base=BrickBase(k,bhp[c]);
    int bw=BRW-2, bh=BRH-2;
    // a drop shadow
    for(int y=0;y<bh;++y) for(int x=0;x<bw;++x){
        int i=(y0+2+y)*W+x0+2+x;
        layer[i]=Mix(layer[i],0xff000000,110);
    }
    for(int y=0;y<bh;++y) for(int x=0;x<bw;++x){
        int col=base;
        if(y<4) col=Mix(col,0xffffffff,(4-y)*22);         // gloss on top
        if(y>=bh-3) col=Mix(col,0xff000000,(y-bh+4)*30);   // shade under
        if(k==K_GOLD && (x-y*2+40)%28<4) col=Mix(col,0xffffffff,120);
        if(k==K_STEEL && y%2==1) col=Mix(col,0xff000000,18);
        if(x==0 || y==0) col=Mix(col,0xffffffff,100);
        if(x==bw-1 || y==bh-1) col=Mix(col,0xff000000,120);
        int i=(y0+1+y)*W+x0+1+x;
        if(k==K_INVIS) col=Mix(layer[i],col,150);          // glass
        layer[i]=col;
    }
    int mx=x0+1+bw/2, my=y0+1+bh/2;
    if(k==K_HARD || k==K_STEEL){
        // rivets, and cracks as it weakens
        FillB(layer,x0+3,y0+3,2,2,0xff303440);
        FillB(layer,x0+BRW-5,y0+3,2,2,0xff303440);
        FillB(layer,x0+3,y0+BRH-5,2,2,0xff303440);
        FillB(layer,x0+BRW-5,y0+BRH-5,2,2,0xff303440);
        int full=k==K_HARD ? 2 : 3;
        if(bhp[c]<full){
            int yy=y0+2;
            for(int x=x0+8;x<x0+BRW-8;++x){
                layer[yy*W+x]=0xff202228;
                if((x*5)%7<3 && yy<y0+BRH-3) ++yy; else if(yy>y0+2) --yy;
            }
        }
    }
    if(k==K_BOMB){
        for(int y=-3;y<=3;++y) for(int x=-3;x<=3;++x) if(x*x+y*y<=10) layer[(my+y)*W+mx+x]=0xff181010;
        FillB(layer,mx+2,my-5,2,2,0xfff0d040);
        FillB(layer,x0+3,y0+5,3,2,0xfff0d040);
        FillB(layer,x0+BRW-6,y0+5,3,2,0xfff0d040);
    }
    if(k==K_CAPS) DrawCharB(layer,'?',mx-2,my-3,1,0xffffffff);
}

void BuildLayer(){
    for(int i=0;i<W*H;++i) layer[i]=bg[i];
    for(int c=0;c<NCELL;++c) DrawCell(c);
}

// ---- particles and the score popups ----------------------------------------------------
void Spark(float x, float y, float vx, float vy, int col, float life){
    int i=pNext;
    pNext=(pNext+1)%NPART;
    pOn[i]=1; ppx[i]=x; ppy[i]=y; pvx[i]=vx; pvy[i]=vy; pCol[i]=col;
    pLife[i]=1; pDecay[i]=1/life;
}

void Burst(float x, float y, int n, int col, float sp){
    for(int k=0;k<n;++k){
        float a=Rnd()*6.2832, v=sp*(0.3+Rnd()*0.7);
        Spark(x,y,cos(a)*v,sin(a)*v-40,col,0.5+Rnd()*0.6);
    }
}

void Popup(char* s, float x, float y, int col){
    int i=puNext;
    puNext=(puNext+1)%NPOP;
    int n=0;
    while(s[n]!=0 && n<23){ puS[i*24+n]=s[n]; ++n; }
    puS[i*24+n]=0;
    puX[i]=x; puY[i]=y; puT[i]=1.2; puCol[i]=col;
}

void AddScore(int n){
    score+=n;
    if(demo==0 && score>=nextLife){
        ++lives;
        nextLife+=20000;
        Popup("EXTRA LIFE",batX,BAT_Y-20,0xffe060b0);
        Sound(S_CAPSULE,0,0.8,batX);
    }
}

// ---- bricks being hit ---------------------------------------------------------------
void DropCapsule(float x, float y){
    int f=-1;
    for(int i=0;i<NCAP;++i) if(cOn[i]==0){ f=i; break; }
    if(f<0) return;
    int sum=0;
    for(int k=0;k<NCKIND;++k) sum+=capWeight[k];
    int r=int(Rnd()*sum), kind=0;
    while(r>=capWeight[kind]){ r-=capWeight[kind]; ++kind; }
    cOn[f]=1; cKind[f]=kind; cx[f]=x; cy[f]=y;
}

void Explode(int c);

void Destroy(int c){
    int k=bk[c];
    if(k==0 || k==K_GOLD) return;
    float x=BX0+(c%COLS)*BRW+BRW/2, y=BY0+(c/COLS)*BRH+BRH/2;
    int col=BrickBase(k,1);
    bk[c]=0;
    --left;
    DrawCell(c);
    int pts=k<=8 ? 50+10*(LROWS-c/COLS) : k==K_HARD ? 120 : k==K_STEEL ? 250 : k==K_BOMB ? 150 : k==K_CAPS ? 100 : 200;
    pts=pts*(1+level/NLEVEL);
    AddScore(pts);
    Burst(x,y,14,col,150);
    for(int i=0;i<6;++i) Spark(x-BRW/2+Rnd()*BRW,y-4+Rnd()*8,(Rnd()-0.5)*60,-Rnd()*60,Mix(col,0xffffffff,140),0.8);
    Sound(S_BRICK,Pent(combo),0.7,x);
    if(combo<14) ++combo;
    if(pts>=200){
        char s[16]; snprintf(s,16,"%d",pts);
        Popup(s,x,y-6,0xffffffff);
    }
    if(k==K_CAPS || Rnd()<0.11) DropCapsule(x,y);
    if(k==K_BOMB) Explode(c);
}

void Explode(int c){
    float x=BX0+(c%COLS)*BRW+BRW/2, y=BY0+(c/COLS)*BRH+BRH/2;
    shake=0.35;
    Sound(S_BOMB,0,1.0,x);
    Burst(x,y,30,0xfff0a030,260);
    Burst(x,y,16,0xfffff0c0,180);
    int r=c/COLS, k=c%COLS;
    for(int dr=-1;dr<=1;++dr) for(int dk=-1;dk<=1;++dk){
        int rr=r+dr, kk=k+dk;
        if(rr<0 || rr>=LROWS || kk<0 || kk>=COLS) continue;
        Destroy(rr*COLS+kk);
    }
}

// the ball (or a laser) hits cell c; 1: it bounces
int HitBrick(int c, int fire){
    int k=bk[c];
    float x=BX0+(c%COLS)*BRW+BRW/2;
    if(k==K_GOLD){
        bflash[c]=1;
        Sound(S_GOLD,0,0.6,x);
        return 1;
    }
    if(k==K_INVIS && bvis[c]==0 && fire==0){
        bvis[c]=1;
        bflash[c]=1;
        DrawCell(c);
        Sound(S_REVEAL,0,0.7,x);
        AddScore(20);
        return 1;
    }
    if(fire!=0){ Destroy(c); return 0; }
    --bhp[c];
    if(bhp[c]<=0) Destroy(c);
    else {
        bflash[c]=1;
        DrawCell(c);
        Sound(S_HARD,k==K_STEEL ? 420 : 300,0.7,x);
        AddScore(10);
    }
    return 1;
}

// the bricks under the ball's box; 1: it bounces
int BallBricks(float x, float y){
    int c0=FloorI((x-R+0.01-BX0)/BRW), c1=FloorI((x+R-0.01-BX0)/BRW);
    int r0=FloorI((y-R+0.01-BY0)/BRH), r1=FloorI((y+R-0.01-BY0)/BRH);
    int bounce=0;
    for(int r=r0;r<=r1;++r){
        if(r<0 || r>=LROWS) continue;
        for(int k=c0;k<=c1;++k){
            if(k<0 || k>=COLS) continue;
            int c=r*COLS+k;
            if(bk[c]!=0 && HitBrick(c,tFire>0 ? 1 : 0)!=0) bounce=1;
        }
    }
    return bounce;
}

// ---- balls ----------------------------------------------------------------------------
int BallsLeft(){
    int n=0;
    for(int i=0;i<NB;++i) if(bOn[i]!=0) ++n;
    return n;
}

int NewBall(){
    for(int i=0;i<NB;++i) if(bOn[i]==0){ bOn[i]=1; bStuck[i]=0; bHeldT[i]=0; return i; }
    return -1;
}

void Serve(){
    for(int i=0;i<NB;++i) bOn[i]=0;
    int i=NewBall();
    bStuck[i]=1;
    bOff[i]=(Rnd()-0.5)*16;
    bx[i]=batX+bOff[i];
    by[i]=BAT_Y-R;
    combo=0;
}

// keeps a ball from going too flat
void Steepen(int i){
    float sp=sqrt(bvx[i]*bvx[i]+bvy[i]*bvy[i]);
    if(sp<1) return;
    if(Abs(bvy[i])<sp*0.28){
        float vy=sp*0.28;
        bvy[i]=bvy[i]<0 ? -vy : vy;
        float vx=sqrt(sp*sp-vy*vy);
        bvx[i]=bvx[i]<0 ? -vx : vx;
    }
}

// sends ball i up at the angle given by where it sits on the bat
void BatAngle(int i, float rel){
    rel=Clamp(rel,-1,1);
    float a=rel*1.1;
    bvx[i]=sin(a)*ballSp;
    bvy[i]=-cos(a)*ballSp;
}

void Launch(int i){
    bStuck[i]=0;
    float rel=bOff[i]/(batW/2);
    if(Abs(rel)<0.08) rel=rel<0 ? -0.15 : 0.15;
    BatAngle(i,rel);
    Sound(S_LAUNCH,0,0.5,bx[i]);
}

void Split(){
    int n0=NB;
    int src[NB];
    int ns=0;
    for(int i=0;i<NB;++i) if(bOn[i]!=0 && bStuck[i]==0){ src[ns]=i; ++ns; }
    for(int s=0;s<ns;++s){
        int i=src[s];
        float a=atan2(bvx[i],-bvy[i]);
        for(int d=-1;d<=1;d+=2){
            int j=NewBall();
            if(j<0) return;
            bx[j]=bx[i]; by[j]=by[i];
            float b=a+d*0.4;
            bvx[j]=sin(b)*ballSp; bvy[j]=-cos(b)*ballSp;
            Steepen(j);
        }
    }
    if(ns==0 && n0>0){
        // all held on the bat: they go out from it at once
        for(int i=0;i<NB;++i) if(bOn[i]!=0 && bStuck[i]!=0){
            for(int d=-1;d<=1;d+=2){
                int j=NewBall();
                if(j<0) return;
                bx[j]=bx[i]; by[j]=by[i];
                BatAngle(j,d*0.5);
            }
            Launch(i);
            return;
        }
    }
}

void MoveBall(int i, float dt){
    if(bStuck[i]!=0){
        bx[i]=batX+bOff[i];
        by[i]=BAT_Y-R;
        return;
    }
    // the speed follows ballSp, the direction stays
    float sp=sqrt(bvx[i]*bvx[i]+bvy[i]*bvy[i]);
    if(sp>0){ bvx[i]=bvx[i]*ballSp/sp; bvy[i]=bvy[i]*ballSp/sp; }
    int n=int(ballSp*dt/2)+1;
    float h=dt/n;
    for(int s=0;s<n;++s){
        bx[i]+=bvx[i]*h;
        if(bx[i]-R<FL){ bx[i]=FL+R; bvx[i]=Abs(bvx[i]); Sound(S_WALL,0,0.3,bx[i]); }
        if(bx[i]+R>FR){ bx[i]=FR-R; bvx[i]=-Abs(bvx[i]); Sound(S_WALL,0,0.3,bx[i]); }
        if(BallBricks(bx[i],by[i])!=0){ bx[i]-=bvx[i]*h; bvx[i]=-bvx[i]; }
        by[i]+=bvy[i]*h;
        if(by[i]-R<FTOP){ by[i]=FTOP+R; bvy[i]=Abs(bvy[i]); Sound(S_WALL,0,0.3,bx[i]); }
        if(BallBricks(bx[i],by[i])!=0){ by[i]-=bvy[i]*h; bvy[i]=-bvy[i]; }
        // the bat
        float half=batW/2;
        if(bvy[i]>0 && by[i]+R>=BAT_Y && by[i]+R<=BAT_Y+BAT_H+4 && bx[i]>=batX-half-R && bx[i]<=batX+half+R){
            by[i]=BAT_Y-R;
            combo=0;
            Sound(S_BAT,0,0.6,bx[i]);
            if(tGlue>0){
                bStuck[i]=1;
                bOff[i]=Clamp(bx[i]-batX,-half,half);
                bHeldT[i]=0;
                return;
            }
            BatAngle(i,(bx[i]-batX)/half);
            if(bot!=0 || demo!=0) botOff=(Rnd()-0.5)*0.9;
        }
        if(barrier>0 && bvy[i]>0 && by[i]+R>=BARRIER_Y){
            by[i]=BARRIER_Y-R;
            bvy[i]=-Abs(bvy[i]);
            --barrier;
            Burst(bx[i],BARRIER_Y,20,0xff60c0ff,160);
            Sound(S_GOLD,0,0.6,bx[i]);
        }
        if(by[i]>H+8){ bOn[i]=0; return; }
    }
    Steepen(i);
}

// ---- capsules, lasers and drifters ------------------------------------------------------
void Apply(int kind){
    if(kind==C_WIDE) batTarget=84;
    if(kind==C_NARROW) batTarget=34;
    if(kind==C_GLUE) tGlue=20;
    if(kind==C_MULTI) Split();
    if(kind==C_LASER) tLaser=15;
    if(kind==C_FIRE) tFire=10;
    if(kind==C_SLOW){ tSlow=12; ballSp=baseSp*0.8; }
    if(kind==C_BARRIER && barrier<3) ++barrier;
    if(kind==C_LIFE) ++lives;
    if(kind==C_WARP){ left=0; AddScore(2000); }
    Sound(kind==C_NARROW ? S_BAD : S_CAPSULE,0,0.8,batX);
    Popup(capName[kind],batX,BAT_Y-16,capCol[kind]);
    AddScore(100);
}

void FireLasers(){
    for(int s=-1;s<=1;s+=2){
        for(int i=0;i<NLAS;++i) if(lOn[i]==0){
            lOn[i]=1; lx[i]=batX+s*(batW/2-4); ly[i]=BAT_Y-4;
            break;
        }
    }
    laserCool=0.22;
    Sound(S_LASER,0,0.4,batX);
}

void Pop(int e){
    eOn[e]=0;
    Burst(ex[e],ey[e],24,0xffb0ff60,180);
    Burst(ex[e],ey[e],10,0xffffffff,120);
    Sound(S_POP,0,0.8,ex[e]);
    AddScore(150);
    Popup("150",ex[e],ey[e]-8,0xffb0ff60);
}

void MoveDrifters(float dt){
    enemyT-=dt;
    int n=0;
    for(int e=0;e<NEN;++e) if(eOn[e]!=0) ++n;
    if(enemyT<=0 && n<NEN && gs==GS_PLAY){
        enemyT=9+Rnd()*7;
        for(int e=0;e<NEN;++e) if(eOn[e]==0){
            int k=Rnd()<0.5 ? 0 : 1;
            eOn[e]=1; ex[e]=k==0 ? 120 : 360; ey[e]=FTOP-4; eph[e]=Rnd()*6.28;
            evx[e]=(Rnd()-0.5)*30;
            gateT[k]=1;
            break;
        }
    }
    for(int k=0;k<2;++k) if(gateT[k]>0) gateT[k]-=dt;
    for(int e=0;e<NEN;++e){
        if(eOn[e]==0) continue;
        eph[e]+=dt*2.2;
        ex[e]+=(evx[e]+sin(eph[e])*45)*dt;
        ey[e]+=(18+sin(eph[e]*0.7)*10)*dt;
        if(ex[e]<FL+8){ ex[e]=FL+8; evx[e]=Abs(evx[e]); }
        if(ex[e]>FR-8){ ex[e]=FR-8; evx[e]=-Abs(evx[e]); }
        if(ey[e]>H+10){ eOn[e]=0; continue; }
        // a ball knocks it out, and goes off at an angle
        for(int i=0;i<NB;++i){
            if(bOn[i]==0 || bStuck[i]!=0) continue;
            float dx=bx[i]-ex[e], dy=by[i]-ey[e];
            if(dx*dx+dy*dy<(R+7)*(R+7)){
                bvx[i]+=(Rnd()-0.5)*ballSp*1.2;
                if(dy<0) bvy[i]=-Abs(bvy[i]); else bvy[i]=Abs(bvy[i]);
                Steepen(i);
                Pop(e);
                break;
            }
        }
        if(eOn[e]==0) continue;
        if(ey[e]+6>=BAT_Y && ey[e]-6<=BAT_Y+BAT_H && Abs(ex[e]-batX)<batW/2+6){
            Pop(e);
            batStun=0.7;
            Sound(S_BAD,0,0.8,batX);
        }
    }
}

// ---- levels and the game ---------------------------------------------------------------
void LoadLevel(int n){
    level=n;
    int m=n%NLEVEL;
    left=0;
    for(int r=0;r<LROWS;++r){
        char* row=levelRows[m*LROWS+r];
        for(int k=0;k<COLS;++k){
            int c=r*COLS+k, ch=row[k];
            int kind=0, hp=1;
            if(ch=='r') kind=1;
            if(ch=='o') kind=2;
            if(ch=='y') kind=3;
            if(ch=='g') kind=4;
            if(ch=='c') kind=5;
            if(ch=='b') kind=6;
            if(ch=='p') kind=7;
            if(ch=='w') kind=8;
            if(ch=='H'){ kind=K_HARD; hp=2; }
            if(ch=='S'){ kind=K_STEEL; hp=3; }
            if(ch=='X') kind=K_GOLD;
            if(ch=='B') kind=K_BOMB;
            if(ch=='?') kind=K_CAPS;
            if(ch=='I'){ kind=K_INVIS; hp=1; }
            bk[c]=kind; bhp[c]=hp; bvis[c]=0; bflash[c]=0;
            if(kind!=0 && kind!=K_GOLD) ++left;
        }
    }
    baseSp=Clamp(235+7*m+45*(n/NLEVEL),200,420);
    ballSp=baseSp;
    for(int i=0;i<NCAP;++i) cOn[i]=0;
    for(int i=0;i<NLAS;++i) lOn[i]=0;
    for(int i=0;i<NEN;++i) eOn[i]=0;
    tGlue=0; tLaser=0; tFire=0; tSlow=0; barrier=0;
    batTarget=52;
    enemyT=10;
    BuildBg();
    BuildLayer();
    msgT=2.5;
}

void NewGame(int n){
    score=0; lives=3; nextLife=20000; batStun=0;
    batX=240; batW=52;
    for(int i=0;i<NPART;++i) pOn[i]=0;
    LoadLevel(n);
    Serve();
    gs=GS_PLAY;
    stateT=0;
}

void LoadHi(){
    FILE* f=fopen("shatterline.sav","r");
    if(f==0) return;
    char s[32];
    s[0]=0;
    fgets(s,32,f);
    fclose(f);
    int n=0;
    for(int i=0;s[i]>='0' && s[i]<='9';++i) n=n*10+s[i]-'0';
    hiScore=n;
}

void SaveHi(){
    if(noSave!=0 || score<=hiScore) return;
    hiScore=score;
    FILE* f=fopen("shatterline.sav","w");
    if(f==0) return;
    fprintf(f,"%d\n",hiScore);
    fclose(f);
}

// ---- the computer's play (the title's game, and -a) --------------------------------------

// where the bat should be: under the first ball coming down, so that it
// leaves at botOff of the half bat
float BotTarget(){
    float best=1e9, tx=batX;
    for(int i=0;i<NB;++i){
        if(bOn[i]==0 || bStuck[i]!=0) continue;
        if(bvy[i]<=0) continue;
        float t=(BAT_Y-R-by[i])/bvy[i];
        if(t<0 || t>=best) continue;
        best=t;
        // fold the straight path between the walls
        float span=FR-FL-2*R;
        float p=bx[i]+bvx[i]*t-(FL+R);
        float m=p-FloorI(p/(2*span))*2*span;
        if(m>span) m=2*span-m;
        tx=FL+R+m;
    }
    if(best>1e8){
        // nothing coming: catch a capsule, or follow the highest ball
        for(int i=0;i<NCAP;++i) if(cOn[i]!=0 && cKind[i]!=C_NARROW) return cx[i];
        for(int i=0;i<NB;++i) if(bOn[i]!=0 && bStuck[i]==0) return bx[i];
        return batX;
    }
    return tx-botOff*batW/2;
}

// ---- update ----------------------------------------------------------------------------
int click=0;              // the mouse button went down this frame

void UpdatePlay(float dt){
    if(msgT>0) msgT-=dt;
    if(batStun>0) batStun-=dt;
    // the bat's width eases to its target
    if(batW<batTarget) batW=batW+120*dt>batTarget ? batTarget : batW+120*dt;
    if(batW>batTarget) batW=batW-120*dt<batTarget ? batTarget : batW-120*dt;
    batX=Clamp(batX,FL+batW/2,FR-batW/2);
    if(tGlue>0) tGlue-=dt;
    if(tLaser>0) tLaser-=dt;
    if(tFire>0) tFire-=dt;
    if(laserCool>0) laserCool-=dt;
    if(tSlow>0) tSlow-=dt;
    else if(ballSp<baseSp+220) ballSp+=2.5*dt;   // the ball speeds up with time
    if(click!=0){
        int held=0;
        for(int i=0;i<NB;++i) if(bOn[i]!=0 && bStuck[i]!=0){ Launch(i); held=1; }
        if(held==0 && tLaser>0 && laserCool<=0) FireLasers();
    }
    for(int i=0;i<NB;++i){
        if(bOn[i]==0) continue;
        if(bStuck[i]!=0 && tGlue>0){
            // a glued ball goes by itself after 3 s
            bHeldT[i]+=dt;
            if(bHeldT[i]>3) Launch(i);
        }
        MoveBall(i,dt);
        if(gs!=GS_PLAY) return;
        if(tFire>0 && bOn[i]!=0 && bStuck[i]==0 && Rnd()<0.6) Spark(bx[i],by[i],(Rnd()-0.5)*40,(Rnd()-0.5)*40,Rnd()<0.5 ? 0xfff0a020 : 0xffffe060,0.3);
    }
    for(int i=0;i<NCAP;++i){
        if(cOn[i]==0) continue;
        cy[i]+=85*dt;
        if(cy[i]+5>=BAT_Y && cy[i]-5<=BAT_Y+BAT_H && Abs(cx[i]-batX)<=batW/2+10){
            cOn[i]=0;
            Apply(cKind[i]);
        } else if(cy[i]>H+10) cOn[i]=0;
    }
    for(int i=0;i<NLAS;++i){
        if(lOn[i]==0) continue;
        ly[i]-=480*dt;
        if(ly[i]<FTOP){ lOn[i]=0; continue; }
        int k=FloorI((lx[i]-BX0)/BRW), r=FloorI((ly[i]-BY0)/BRH);
        if(r>=0 && r<LROWS && k>=0 && k<COLS && bk[r*COLS+k]!=0){
            HitBrick(r*COLS+k,0);
            Burst(lx[i],ly[i],4,0xffff8080,80);
            lOn[i]=0;
            continue;
        }
        for(int e=0;e<NEN;++e){
            if(eOn[e]!=0 && Abs(lx[i]-ex[e])<8 && Abs(ly[i]-ey[e])<8){ Pop(e); lOn[i]=0; break; }
        }
    }
    MoveDrifters(dt);
    for(int c=0;c<NCELL;++c) if(bflash[c]>0) bflash[c]-=dt*5;
    if(left<=0){
        gs=GS_CLEAR;
        stateT=0;
        AddScore(1000*(1+level/NLEVEL));
        Sound(S_CLEAR,0,0.9,240);
        for(int i=0;i<NB;++i) if(bOn[i]!=0) Burst(bx[i],by[i],20,0xffffffff,200);
        return;
    }
    if(BallsLeft()==0){
        --lives;
        gs=GS_LOST;
        stateT=0;
        Sound(S_LOSE,0,0.9,batX);
        Burst(batX,BAT_Y,40,0xff60c0ff,220);
        for(int i=0;i<NCAP;++i) cOn[i]=0;
        for(int i=0;i<NLAS;++i) lOn[i]=0;
        tGlue=0; tLaser=0; tFire=0; tSlow=0; barrier=0;
        batTarget=52;
    }
}

void UpdateEffects(float dt){
    if(shake>0) shake-=dt;
    for(int i=0;i<NPART;++i){
        if(pOn[i]==0) continue;
        ppx[i]+=pvx[i]*dt;
        ppy[i]+=pvy[i]*dt;
        pvy[i]+=260*dt;
        pLife[i]-=pDecay[i]*dt;
        if(pLife[i]<=0 || ppy[i]>H) pOn[i]=0;
    }
    for(int i=0;i<NPOP;++i) if(puT[i]>0){ puT[i]-=dt; puY[i]-=22*dt; }
}

// ---- drawing ----------------------------------------------------------------------------
void DrawBat(){
    int x0=FloorI(batX-batW/2), w=int(batW+0.5);
    int stun=batStun>0 && (int(batStun*20)&1)==1;
    int end=tGlue>0 ? 0xff50e070 : tLaser>0 ? 0xffe84040 : 0xff40c8f0;
    if(stun) end=0xffffffff;
    // the shadow
    BlendRect(x0+3,BAT_Y+3,w,BAT_H,0xff000000,90);
    for(int y=0;y<BAT_H;++y){
        int in=y==0 || y==BAT_H-1 ? 2 : y==1 || y==BAT_H-2 ? 1 : 0;
        int body=Mix(0xffd8e0ec,0xff3a4458,y*256/BAT_H);
        for(int x=in;x<w-in;++x){
            int col=x<6 || x>=w-6 ? Mix(end,0xff000000,y*20) : body;
            if(y==1 && x>=6 && x<w-6) col=0xfff4f8ff;
            if(stun) col=Mix(col,0xffff4040,120);
            scr[(BAT_Y+y)*W+x0+x]=col;
        }
    }
    Glow(x0+3,BAT_Y+4,8,end,70);
    Glow(x0+w-3,BAT_Y+4,8,end,70);
    if(tLaser>0){
        FillB(scr,x0+2,BAT_Y-4,3,4,0xffa0a8b8);
        FillB(scr,x0+w-5,BAT_Y-4,3,4,0xffa0a8b8);
        FillB(scr,x0+3,BAT_Y-5,1,1,0xffff6060);
        FillB(scr,x0+w-4,BAT_Y-5,1,1,0xffff6060);
    }
}

void DrawBall(int i){
    float x=bx[i], y=by[i];
    if(tFire>0){
        Glow(x,y,11,0xfff08020,150);
        Disc(x,y,R,0xffffd060);
        Disc(x-0.6,y-0.6,1.2,0xffffffff);
    } else {
        // a trail, then the glow and the ball
        if(bStuck[i]==0) for(int k=1;k<=4;++k) Glow(x-bvx[i]*k*0.008,y-bvy[i]*k*0.008,R+1-k*0.4,0xff80c0ff,60-k*12);
        Glow(x,y,9,0xff80c8ff,70);
        Disc(x,y,R,0xffe8f4ff);
        Disc(x-0.8,y-0.8,1.1,0xffffffff);
    }
}

void DrawCapsule(int i){
    int x0=FloorI(cx[i])-10, y0=FloorI(cy[i])-4;
    int col=capCol[cKind[i]];
    float t=Time();
    for(int y=0;y<9;++y){
        int in=y==0 || y==8 ? 2 : y==1 || y==7 ? 1 : 0;
        for(int x=in;x<20-in;++x){
            int c=Mix(col,0xffffffff,y<3 ? (3-y)*50 : 0);
            if(y>=6) c=Mix(c,0xff000000,(y-5)*40);
            // a band of light turns round the pill
            int band=(x+int(t*30))%20;
            if(band<2) c=Mix(c,0xffffffff,90);
            BlendPx(x0+x,y0+y,c,256);
        }
    }
    DrawCharB(scr,capLetter[cKind[i]][0],x0+8,y0+1,1,0xff101010);
}

void DrawDrifter(int e){
    float x=ex[e], y=ey[e];
    Glow(x,y,13,0xff60ff80,60);
    Disc(x,y,5,0xff204830);
    Disc(x,y,3.5,Mix(0xff60ff80,0xffffffff,int(128+120*sin(eph[e]*3))));
    for(int k=0;k<4;++k){
        float a=eph[e]*1.7+k*1.5708;
        Disc(x+cos(a)*8,y+sin(a)*8,1.3,0xffb0ff60);
    }
}

void DrawHud(){
    char s[48];
    if(demo!=0){
        // the title: only the high score
        snprintf(s,48,"HI %06d",hiScore);
        Text(s,W/2-TextW(s,1)/2,6,1,0xffa0a8b8);
        return;
    }
    snprintf(s,48,"SCORE %06d",score);
    Text(s,6,6,1,0xffe8eef4);
    snprintf(s,48,"HI %06d",hiScore > score ? hiScore : score);
    Text(s,W/2-TextW(s,1)/2,6,1,0xffa0a8b8);
    snprintf(s,48,"LEVEL %d",level+1);
    Text(s,W-6-TextW(s,1)-60,6,1,0xffe8eef4);
    // lives: small bats
    for(int k=0;k<lives && k<6;++k){
        int x=W-52+k*8;
        FillB(scr,x,8,6,3,0xff40c8f0);
        FillB(scr,x+1,8,4,1,0xffd8e0ec);
    }
    // the powers running, with their time
    int px=110;
    for(int k=0;k<4;++k){
        float t=k==0 ? tGlue : k==1 ? tLaser : k==2 ? tFire : tSlow;
        if(t<=0) continue;
        int kind=k==0 ? C_GLUE : k==1 ? C_LASER : k==2 ? C_FIRE : C_SLOW;
        FillB(scr,px,5,9,9,capCol[kind]);
        DrawCharB(scr,capLetter[kind][0],px+2,6,1,0xff101010);
        FillB(scr,px+11,12,int(t*1.5),2,capCol[kind]);
        px+=40;
    }
    if(barrier>0){
        snprintf(s,48,"B%d",barrier);
        Text(s,px,6,1,capCol[C_BARRIER]);
    }
}

void DrawGame(){
    // the layer, shaken after a blast
    int sx=0, sy=0;
    if(shake>0){ sx=int((Rnd()-0.5)*8*shake/0.35); sy=int((Rnd()-0.5)*8*shake/0.35); }
    if(sx==0 && sy==0) for(int i=0;i<W*H;++i) scr[i]=layer[i];
    else for(int y=0;y<H;++y){
        int yy=y-sy;
        if(yy<0) yy=0;
        if(yy>=H) yy=H-1;
        for(int x=0;x<W;++x){
            int xx=x-sx;
            if(xx<0) xx=0;
            if(xx>=W) xx=W-1;
            scr[y*W+x]=layer[yy*W+xx];
        }
    }
    for(int c=0;c<NCELL;++c){
        if(bflash[c]<=0) continue;
        int x0=BX0+(c%COLS)*BRW+1, y0=BY0+(c/COLS)*BRH+1;
        BlendRect(x0,y0,BRW-2,BRH-2,0xffffffff,int(bflash[c]*200));
    }
    for(int k=0;k<2;++k) if(gateT[k]>0){
        int gx=k==0 ? 120 : 360;
        Glow(gx,FTOP-2,18,0xff60ff80,int(gateT[k]*120));
    }
    if(barrier>0){
        int pulse=int(140+60*sin(Time()*6));
        BlendRect(FL,BARRIER_Y,FR-FL,2,0xff60c0ff,pulse);
        for(int x=FL;x<FR;x+=6) AddPx(x,BARRIER_Y-1,0xff60c0ff,pulse);
    }
    for(int i=0;i<NCAP;++i) if(cOn[i]!=0) DrawCapsule(i);
    for(int e=0;e<NEN;++e) if(eOn[e]!=0) DrawDrifter(e);
    for(int i=0;i<NLAS;++i) if(lOn[i]!=0){
        FillB(scr,FloorI(lx[i]),FloorI(ly[i]),2,7,0xffffe0e0);
        Glow(lx[i]+1,ly[i]+3,5,0xffff4040,90);
    }
    if(gs!=GS_LOST && gs!=GS_OVER) DrawBat();
    for(int i=0;i<NPART;++i){
        if(pOn[i]==0) continue;
        int k=int(pLife[i]*256);
        if(k>256) k=256;
        BlendPx(FloorI(ppx[i]),FloorI(ppy[i]),pCol[i],k);
        BlendPx(FloorI(ppx[i])+1,FloorI(ppy[i]),pCol[i],k/2);
    }
    if(gs==GS_PLAY || gs==GS_PAUSE) for(int i=0;i<NB;++i) if(bOn[i]!=0) DrawBall(i);
    for(int i=0;i<NPOP;++i) if(puT[i]>0){
        int k=puT[i]>0.4 ? 256 : int(puT[i]/0.4*256);
        int col=Mix(0xff000000,puCol[i],k);
        Text(puS+i*24,FloorI(puX[i])-TextW(puS+i*24,1)/2,FloorI(puY[i]),1,col);
    }
    DrawHud();
}

void Darken(int k){
    for(int y=HUD;y<H;++y) for(int x=0;x<W;++x) scr[y*W+x]=Mix(scr[y*W+x],0xff000000,k);
}

void DrawLogo(int y){
    char* s="SHATTERLINE";
    int sc=5;
    int x0=W/2-TextW(s,sc)/2;
    float t=Time();
    for(int i=0;s[i]!=0;++i){
        int col=brickCol[1+(i+int(t*3))%8];
        int dy=int(sin(t*3+i*0.6)*3);
        DrawCharB(scr,s[i],x0+i*6*sc+3,y+dy+3,sc,0xff000000);
        DrawCharB(scr,s[i],x0+i*6*sc,y+dy,sc,col);
    }
}

// ---- main -----------------------------------------------------------------------------
int ReadNum(char* v){
    int n=0;
    for(int k=0;v[k]>='0' && v[k]<='9';++k) n=n*10+v[k]-'0';
    return n;
}

int main(int argc, char** argv){
    int fixed=0, shotAt=0, startLevel=0, noTitle=0, quiet=0, verbose=0;
    char* shotName="shatterline.png";
    for(int i=1;i<argc;++i){
        char* a=argv[i];
        if(a[0]!='-') continue;
        if(a[1]=='a'){ bot=1; noSave=1; }
        if(a[1]=='f') fixed=1;
        if(a[1]=='t') noTitle=1;
        if(a[1]=='q') quiet=1;
        if(a[1]=='v') verbose=1;
        if(a[1]=='l' && i+1<argc){ ++i; startLevel=ReadNum(argv[i])-1; if(startLevel<0) startLevel=0; }
        if(a[1]=='S' && i+1<argc){ ++i; shotAt=ReadNum(argv[i]); }
        if(a[1]=='o' && i+1<argc){ ++i; shotName=argv[i]; }
        if(a[1]=='r' && i+1<argc){ ++i; rseed=ReadNum(argv[i]); }
    }
    if(startLevel>0 || bot!=0) noTitle=1;
    scr=(int*)malloc(W*H*4);
    bg=(int*)malloc(W*H*4);
    layer=(int*)malloc(W*H*4);
    LoadHi();
    if(noTitle!=0) NewGame(startLevel);
    else {
        demo=1;
        NewGame(int(Rnd()*4));
        gs=GS_TITLE;
    }
    int prevMb=0, mCap=0, frame=0, clickEvents=0;
    float last=Time();
    while(true){
        float now=Time();
        float dt=now-last;
        last=now;
        if(dt>0.05) dt=0.05;
        if(fixed!=0) dt=1.0/60;
        stateT+=dt;
        // keys and clicks, from the event queue (a click between two
        // frames isn't lost); the button's state is the fallback
        int downs=0;
        SScincEvent ev;
        while(GetScincEvent(ev)){
            if(ev.type=='MLDN' && (ev.z&1)!=0){ ++downs; clickEvents=1; }
            if(ev.type!='KBDN') continue;
            int key=ev.x;
            if(verbose!=0) printf("key %d\n",key);
            if(key=='m'){ muted=1-muted; if(muted!=0) for(int i=0;i<NV;++i) vOn[i]=0; }
            if(key=='p' || key==1000){
                if(gs==GS_PLAY) gs=GS_PAUSE;
                else if(gs==GS_PAUSE) gs=GS_PLAY;
            }
        }
        int mx=0, my=0, mb=0;
        GetMouseState(mx,my,mb);
        click=clickEvents!=0 ? downs>0 : (mb&1)!=0 && (prevMb&1)==0;
        prevMb=mb;
        int playing=gs==GS_PLAY && demo==0 && bot==0;
        if(playing){
            int mdx=0, mdy=0;
            if(GetMouseMotion(mdx,mdy)==1){
                mCap=1;
                if(batStun<=0) batX+=mdx*0.5;
            } else if(mCap==1){
                gs=GS_PAUSE;      // the capture ended (focus lost, or Esc in a page)
                mCap=0;
            } else if(SetMouseCapture(1)==1) mCap=1;
            else if(batStun<=0) batX=mx;
        } else if(mCap==1){
            SetMouseCapture(0);
            mCap=0;
        }
        if(gs==GS_TITLE){
            if(click!=0){
                demo=0;
                click=0;
                NewGame(0);
            }
        } else if(gs==GS_PAUSE){
            if(click!=0){ gs=GS_PLAY; click=0; }
        } else if(gs==GS_OVER){
            if(click!=0 && stateT>1){
                demo=1;
                NewGame(int(Rnd()*4));
                gs=GS_TITLE;
                click=0;
            }
        }
        if(demo!=0 || bot!=0){
            // the computer moves the bat, at a hand's speed
            float tx=BotTarget();
            float d=tx-batX, mv=900*dt;
            if(batStun<=0) batX+=d>mv ? mv : d<-mv ? -mv : d;
            click=0;
            for(int i=0;i<NB;++i) if(bOn[i]!=0 && bStuck[i]!=0 && stateT>0.6) click=1;
            if(tLaser>0 && laserCool<=0) click=1;
        }
        // the world, in steps of at most 1/120 s
        if(gs==GS_PLAY || gs==GS_TITLE){
            int was=gs;
            if(gs==GS_TITLE) gs=GS_PLAY;
            int n=int(dt*120)+1;
            for(int s=0;s<n && gs==GS_PLAY;++s){
                UpdatePlay(dt/n);
                click=0;
            }
            if(was==GS_TITLE){
                // the title's game goes on by itself
                if(gs==GS_LOST){ lives=3; Serve(); }
                if(gs==GS_CLEAR) LoadLevel((level+1)%4);
                if(gs!=GS_PLAY) Serve();
                gs=GS_TITLE;
            }
        }
        UpdateEffects(dt);
        if(gs==GS_LOST && stateT>1.6){
            if(lives>0){ Serve(); gs=GS_PLAY; stateT=0; }
            else { gs=GS_OVER; stateT=0; SaveHi(); }
        }
        if(gs==GS_CLEAR){
            for(int i=0;i<NB;++i) bOn[i]=0;
            if(stateT>2.6){
                LoadLevel(level+1);
                Serve();
                gs=GS_PLAY;
                stateT=0;
            }
        }
        // the picture
        DrawGame();
        if(gs==GS_TITLE){
            Darken(90);
            BlendRect(40,70,W-80,250,0xff000000,150);
            DrawLogo(90);
            TextC("BREAK EVERY BRICK. CATCH THE CAPSULES.",W/2,160,1,0xffc0c8d8);
            TextC("THE MOUSE MOVES THE BAT, THE BUTTON LAUNCHES AND FIRES",W/2,174,1,0xffc0c8d8);
            if((int(Time()*2)&1)==0) TextC("CLICK TO PLAY",W/2,214,2,0xffffffff);
            char s[40];
            snprintf(s,40,"HIGH SCORE %d",hiScore);
            TextC(s,W/2,250,1,0xfff2d43a);
            TextC("P PAUSE   M SOUND",W/2,300,1,0xff8890a0);
        } else if(gs==GS_PAUSE){
            Darken(120);
            TextC("PAUSED",W/2,140,4,0xfff2d43a);
            TextC("CLICK, P OR ESC TO GO ON",W/2,190,1,0xffc0c8d8);
        } else if(gs==GS_OVER){
            Darken(120);
            TextC("GAME OVER",W/2,130,4,0xffe8413c);
            char s[40];
            snprintf(s,40,"SCORE %d",score);
            TextC(s,W/2,180,2,0xffffffff);
            if(score>=hiScore && score>0) TextC("A NEW HIGH SCORE",W/2,210,1,0xfff2d43a);
            if(stateT>1) TextC("CLICK FOR THE TITLE",W/2,240,1,0xffc0c8d8);
        } else if(gs==GS_CLEAR){
            TextC("LEVEL CLEAR",W/2,150,3,0xff53c848);
            char s[40];
            snprintf(s,40,"BONUS %d",1000*(1+level/NLEVEL));
            TextC(s,W/2,186,1,0xffffffff);
        } else if(msgT>0){
            char s[40];
            snprintf(s,40,"LEVEL %d",level+1);
            TextC(s,W/2,250,3,0xffffffff);
            TextC(levelName[level%NLEVEL],W/2,282,1,0xfff2d43a);
            if(gs==GS_PLAY && bot==0) TextC("CLICK TO LAUNCH",W/2,298,1,0xffc0c8d8);
        }
        if(quiet==0) PumpSfx();
        g.BitBlt(scr,W,H,0,0);
        Present();
        ++frame;
        if(verbose!=0 && frame%60==0) printf("frame %d: state %d bat %.1f captured %d balls %d lives %d\n",frame,gs,batX,mCap,BallsLeft(),lives);
        if(shotAt>0 && frame>=shotAt){
            g.WriteImage(shotName,"png","");
            printf("frame %d: level %d score %d lives %d bricks left %d, wrote %s\n",frame,level+1,score,lives,left,shotName);
            return 0;
        }
        if(fixed==0){
            float spent=Time()-now;
            if(spent<0.012) Wait(0.012-spent);
        }
    }
    return 0;
}
