// Nine Men's Morris against the computer, or for two players.
//
//   Scinc morris.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// Each side has nine men. First the sides take turns placing them on empty
// points; then they take turns moving a man along a line to a free
// neighbouring point. Three men of one side in a row along a line make a
// mill, and closing a mill (by placing or by moving) removes one of the
// other side's men: one that is not in a mill, unless all of them are.
// With Flying on, a side down to three men may move a man to any free
// point. A side loses when it has only two men left or can't move. Draw:
// the same position for the third time, or 50 moves by each side with no
// man placed or removed. White begins.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing) and pauses
// the game meanwhile; ending it goes back to setup.
//
// Mouse: click an empty point to place a man; to move, click a man, then
// the point it goes to. After closing a mill, click the man to remove.
// Right click or Esc takes the move back before the removal. Keys: N new
// game, U or Backspace undo.
//
// The computer searches with alpha-beta (negamax) and a transposition table.
// Easy looks 2 moves ahead and adds noise to its choice, Medium 4, Hard as
// deep as 3 seconds allow.

#include <stdio.h>

#define G_SCREEN_WIDTH 820
#define G_SCREEN_HEIGHT 600
#define G_SCREEN_SCALE 1  // unscaled; -x2 makes a window twice as big
#define G_SCREEN_MODE 1   // XShm: faster presents

#include "graphics.h"
#include "../../ws.h"
#include "../../graphic/font.h"
#include "../../graphic/letters.h"
#include "../../graphic/gtext.h"

Graph g;
CFont* pfont=0;

typedef char* pchar;

// rendering scale: 1 normally, 2 with -x2. Paths go through the path
// transform; fillrect, Circle and stroke widths multiply by SC themselves;
// mouse positions are divided back.
float SC=1;

#include "morris.h"

// ---------------------------------------------------------------- game

#define MAXH 1000
#define TXTL 12
char hTxt[12000];    // MAXH*TXTL
int hN=0;

// 0 playing, 1 won (winner): the other side has two men left, 2 won: the
// other side can't move, 3 drawn by the 50 moves, 4 by repetition
int gameOver=0;
int winner=0;
int lastFrom=-1;
int lastTo=-1;
int lastRem=-1;

int player[2];       // [0] White, [1] Black: 0 human, 1 computer

int PlayerOf(int s)
{
	if(s>0)return player[0];
	return player[1];
}

// the UI's move being built: a man picked (selFrom), and after a mill the
// point it went to (selTo) while the man to remove is chosen
int selFrom=-1;
int selTo=-1;
int remStep=0;

// a move being shown, before it goes onto the board
int animOn=0;
float animT0=0;
float animMove=0.25;   // the man's slide or drop
float animFade=0.25;   // then the removed man fades
int aMove=0;

int thinking=0;

int setup=1;
int dlg=0;
int dlgFor=-1;

void CheckEnd()
{
	gameOver=0;
	int k=KI(side);
	if(hand[k]+men[k]<3)
	{
		gameOver=1;
		winner=-side;
		return;
	}
	if(Gen(UIPLY)==0)
	{
		gameOver=2;
		winner=-side;
		return;
	}
	if(quiet>=100)
	{
		gameOver=3;
		return;
	}
	if(RepCount()>=2)gameOver=4;
}

void LastMove()
{
	lastFrom=-1;
	lastTo=-1;
	lastRem=-1;
	if(sp>0)
	{
		int m=uMove[sp-1];
		lastFrom=From(m);
		lastTo=To(m);
		lastRem=Rem(m);
	}
}

void ClearSel()
{
	selFrom=-1;
	selTo=-1;
	remStep=0;
}

void NewGame()
{
	NewPosition();
	ClearTT();
	hN=0;
	gameOver=0;
	winner=0;
	LastMove();
	ClearSel();
	animOn=0;
	thinking=0;
	CheckEnd();
}

void DoMove(int m)
{
	animOn=0;
	if(hN<MAXH&&sp<MAXSTK-MAXPLY-2)
	{
		char t[TXTL];
		MoveText(m,t);
		for(int i=0;i<TXTL;i++)
		{
			hTxt[hN*TXTL+i]=t[i];
			if(t[i]==0)break;
		}
		Make(m);
		hN++;
	}
	LastMove();
	ClearSel();
	CheckEnd();
}

void StartMove(int m, float dMove)
{
	aMove=m;
	animMove=dMove;
	animT0=Time();
	animOn=1;
}

float AnimLen()
{
	float d=animMove;
	if(Rem(aMove)>=0)d+=animFade;
	return d;
}

void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(animOn!=0)return;
	if(hN==0)return;
	Unmake();
	hN--;
	if(player[0]+player[1]<2)
	{
		while(hN>0&&PlayerOf(side)!=0)
		{
			Unmake();
			hN--;
		}
	}
	gameOver=0;
	ClearSel();
	thinking=0;
	LastMove();
	CheckEnd();
}

// ---------------------------------------------------------------- layout

#define BX 40
#define BY 44
#define BW 512
#define GX 80
#define GY 84
#define GS 72
#define PX 594
#define PW 206
#define BTN_Y 140
#define BTN_H 28
#define BTN_S 34
#define NBTN 6
#define CAP_Y 366
#define LIST_Y 434

float PtX(int p)
{
	return GX+ptC[p]*GS;
}
float PtY(int p)
{
	return GY+(6-ptR[p])*GS;
}

// the point under the mouse, or -1
int PtAt(int x, int y)
{
	for(int p=0;p<24;p++)
	{
		float dx=x-PtX(p);
		float dy=y-PtY(p);
		if(dx*dx+dy*dy<28*28)return p;
	}
	return -1;
}

int BtnAt(int x, int y)
{
	if(x<PX)return -1;
	if(x>PX+PW)return -1;
	for(int i=0;i<NBTN;i++)
	{
		int y0=BTN_Y+i*BTN_S;
		if(y>=y0&&y<y0+BTN_H)return i;
	}
	return -1;
}

// ---------------------------------------------------------------- drawing

void Circle(float x, float y, float r, float w, float a, int c)
{
	g.Circle(x*SC,y*SC,r*SC,w*SC,a*SC,c);
}

void Rect(float x, float y, float w, float h, int c)
{
	g.rgba32(c);
	g.fillrect(x*SC,y*SC,w*SC,h*SC);
}

void Stroke(float r, float k)
{
	g.width(r*SC,k);
	g.stroke();
}

int TextLen(char* s)
{
	int n=0;
	while(s[n]!=0)n++;
	return n;
}

void Text(char* s, float x, float y, float sc, int c, float r)
{
	g.clear();
	DrawText(g,*pfont,s,0,x,y,sc,sc);
	g.fin();
	g.rgba32(c);
	Stroke(r,2.);
}

void TextC(char* s, float cx, float cy, float sc, int c, float r)
{
	float tw=(TextLen(s)*6-2)*sc;
	Text(s,cx-tw/2,cy+3.5*sc,sc,c,r);
}

void Frame(float x, float y, float w, float h, int c, float r)
{
	g.clear();
	g.M(x,y);
	g.L(x+w,y);
	g.L(x+w,y+h);
	g.L(x,y+h);
	g.close();
	g.fin();
	g.rgba32(c);
	Stroke(r,r*2);
}

// a man of side s at (x, y), radius r, opacity a 0..255
void Man(float x, float y, int s, float r, int a)
{
	int al=a<<24;
	float k=r/24;
	Circle(x+2*k,y+4*k,0,r-1,3*k,((a*90/255)<<24));
	if(s>0)
	{
		Circle(x,y,0,r,1.2,al|0xf2ead8);
		Circle(x,y,r,0.8,1,al|0x9a8a70);
		Circle(x,y,r*0.62,0.7,1.2,al|0xc8b898);
		Circle(x-r*0.3,y-r*0.36,0,r*0.2,r*0.36,((a*110/255)<<24)|0xffffff);
	}
	else
	{
		Circle(x,y,0,r,1.2,al|0x2e2a28);
		Circle(x,y,r,0.8,1,al|0x0a0808);
		Circle(x,y,r*0.62,0.7,1.2,al|0x4a4440);
		Circle(x-r*0.3,y-r*0.36,0,r*0.2,r*0.36,((a*45/255)<<24)|0xffffff);
	}
}

void Line(float x0, float y0, float x1, float y1)
{
	g.M(x0,y0);
	g.L(x1,y1);
}

void DrawBoard()
{
	// wood, with a few darker grain bands
	Rect(BX-22,BY-22,BW+44,BW+44,0xff3c2a1c);
	Rect(BX-3,BY-3,BW+6,BW+6,0xff1e140c);
	Rect(BX,BY,BW,BW,0xffd2a468);
	for(int i=0;i<9;i++)
	{
		float y=BY+20+i*57+((i*37)%23);
		Rect(BX,y,BW,3+(i%3),0x18603a10);
	}
	// the three squares and the four lines joining them
	g.clear();
	for(int q=0;q<3;q++)
	{
		float a=GX+q*GS;
		float b2=GX+(6-q)*GS;
		float c=GY+q*GS;
		float d=GY+(6-q)*GS;
		g.M(a,c);
		g.L(b2,c);
		g.L(b2,d);
		g.L(a,d);
		g.close();
	}
	Line(GX+3*GS,GY,GX+3*GS,GY+2*GS);
	Line(GX+3*GS,GY+4*GS,GX+3*GS,GY+6*GS);
	Line(GX,GY+3*GS,GX+2*GS,GY+3*GS);
	Line(GX+4*GS,GY+3*GS,GX+6*GS,GY+3*GS);
	g.fin();
	g.rgba32(0xff4a2c12);
	Stroke(2.2,2.);
	for(int p=0;p<24;p++)Circle(PtX(p),PtY(p),0,6,1.2,0xff4a2c12);

	char b2[4];
	b2[1]=0;
	for(int i=0;i<7;i++)
	{
		b2[0]='a'+i;
		TextC(b2,GX+i*GS,BY+BW+11,1.5,0xffd8c0a0,1.1);
		TextC(b2,GX+i*GS,BY-11,1.5,0xffd8c0a0,1.1);
		b2[0]='7'-i;
		TextC(b2,BX-11,GY+i*GS,1.5,0xffd8c0a0,1.1);
		TextC(b2,BX+BW+11,GY+i*GS,1.5,0xffd8c0a0,1.1);
	}
}

int HumanTurn()
{
	if(setup!=0)return 0;
	if(dlg!=0)return 0;
	if(gameOver!=0)return 0;
	if(animOn!=0)return 0;
	if(PlayerOf(side)!=0)return 0;
	return 1;
}

// does a UI move go from `from` to `to` (and remove rem, when rem >= -1)?
int HasMove(int from, int to)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		if(From(m)==from&&To(m)==to)return 1;
	}
	return 0;
}

int MillMove(int from, int to)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		if(From(m)==from&&To(m)==to&&Rem(m)>=0)return 1;
	}
	return 0;
}

int FindMove(int from, int to, int rem)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		if(From(m)==from&&To(m)==to&&Rem(m)==rem)return m;
	}
	return -1;
}

int Movable(int p)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		if(From(mv[UIPLY*MAXM+i])==p)return 1;
	}
	return 0;
}

void DrawMen(float T, int mx, int my)
{
	// the last move: where from and to, and a cross where a man was taken
	if(animOn==0&&remStep==0)
	{
		if(lastFrom>=0)Circle(PtX(lastFrom),PtY(lastFrom),11,1.5,1.2,0xa0f0c040);
		if(lastTo>=0)Circle(PtX(lastTo),PtY(lastTo),0,28,2,0x50f0c040);
		if(lastRem>=0)
		{
			float x=PtX(lastRem);
			float y=PtY(lastRem);
			g.clear();
			Line(x-9,y-9,x+9,y+9);
			Line(x-9,y+9,x+9,y-9);
			g.fin();
			g.rgba32(0xa0c03020);
			Stroke(2,2.);
		}
	}

	float f=1;
	float fade=1;
	int af=-1;
	int at=-1;
	int ar=-1;
	if(animOn!=0)
	{
		float t=T-animT0;
		if(animMove>0)f=t/animMove;
		if(f>1)f=1;
		f=f*f*(3-2*f);
		fade=1-(t-animMove)/animFade;
		if(fade>1)fade=1;
		if(fade<0)fade=0;
		af=From(aMove);
		at=To(aMove);
		ar=Rem(aMove);
	}
	for(int p=0;p<24;p++)
	{
		int v=bd[p];
		if(v==0)continue;
		if(p==af)continue;
		if(remStep!=0&&p==selFrom)continue;
		int a=255;
		if(p==ar)a=int(255*fade);
		if(a<=0)continue;
		Man(PtX(p),PtY(p),v,22,a);
	}
	if(remStep!=0)Man(PtX(selTo),PtY(selTo),side,22,255);
	if(animOn!=0)
	{
		int s=side;
		if(af>=0)s=bd[af];
		if(af<0)
		{
			// placed: drops in from a little above
			Man(PtX(at),PtY(at)-(1-f)*16,s,22,int(255*f));
		}
		else
		{
			float x=PtX(af)+(PtX(at)-PtX(af))*f;
			float y=PtY(af)+(PtY(at)-PtY(af))*f;
			Man(x,y,s,22,255);
		}
	}

	if(HumanTurn()==0)return;
	int n=mvN[UIPLY];
	if(remStep!=0)
	{
		// the men that may be removed
		for(int i=0;i<n;i++)
		{
			int m=mv[UIPLY*MAXM+i];
			if(From(m)!=selFrom||To(m)!=selTo)continue;
			int r=Rem(m);
			Circle(PtX(r),PtY(r),25,2.5,1.5,0xe0e04030);
		}
		int h=PtAt(mx,my);
		if(h>=0)
		{
			if(FindMove(selFrom,selTo,h)!=-1)Circle(PtX(h),PtY(h),0,8,2,0xe0e04030);
		}
		return;
	}
	if(hand[KI(side)]>0)
	{
		// where a man may be placed
		int h=PtAt(mx,my);
		if(h>=0)
		{
			if(HasMove(-1,h)!=0)Man(PtX(h),PtY(h),side,22,110);
		}
		return;
	}
	if(selFrom<0)
	{
		for(int p=0;p<24;p++)
		{
			if(Movable(p)!=0)Circle(PtX(p),PtY(p),26,1.2,1.2,0xc060e070);
		}
		return;
	}
	Circle(PtX(selFrom),PtY(selFrom),26,2,1.2,0xffffd040);
	for(int t=0;t<24;t++)
	{
		if(HasMove(selFrom,t)!=0)Circle(PtX(t),PtY(t),0,8,1.5,0xd030a040);
	}
}

// ---------------------------------------------------------------- panel

#define B_NEW 0
#define B_UNDO 1
#define B_WHITE 2
#define B_BLACK 3
#define B_LEVEL 4
#define B_FLY 5

char* BtnText(int i)
{
	if(i==B_NEW)
	{
		if(setup!=0)return "Start game";
		return "New game";
	}
	if(i==B_UNDO)return "Undo";
	if(i==B_WHITE)
	{
		if(player[0]==0)return "White: Human";
		return "White: Computer";
	}
	if(i==B_BLACK)
	{
		if(player[1]==0)return "Black: Human";
		return "Black: Computer";
	}
	if(i==B_LEVEL)
	{
		if(level==0)return "Level: Easy";
		if(level==1)return "Level: Medium";
		return "Level: Hard";
	}
	if(flying!=0)return "Flying: On";
	return "Flying: Off";
}

void Status(char* s, char* s2)
{
	s2[0]=0;
	if(setup!=0)
	{
		snprintf(s,64,"Set up, then Start");
		return;
	}
	if(gameOver==1||gameOver==2)
	{
		if(winner>0)snprintf(s,64,"White wins");
		else snprintf(s,64,"Black wins");
		if(gameOver==1)
		{
			if(winner>0)snprintf(s2,64,"Black has two men left");
			else snprintf(s2,64,"White has two men left");
		}
		else
		{
			if(winner>0)snprintf(s2,64,"Black can't move");
			else snprintf(s2,64,"White can't move");
		}
		return;
	}
	if(gameOver>=3)
	{
		snprintf(s,64,"Draw");
		if(gameOver==3)snprintf(s2,64,"50 moves, nothing placed or taken");
		else snprintf(s2,64,"the same position three times");
		return;
	}
	if(thinking!=0)
	{
		snprintf(s,64,"Computer thinks...");
		return;
	}
	if(remStep!=0)
	{
		snprintf(s,64,"Remove a man");
		snprintf(s2,64,"a mill!");
		return;
	}
	char* who="White";
	if(side<0)who="Black";
	int k=KI(side);
	if(hand[k]>0)snprintf(s,64,"%s to place",who);
	else snprintf(s,64,"%s to move",who);
	if(hand[k]==0&&Flies(side)!=0)snprintf(s2,64,"three men left: may fly");
}

// the men still to place, on a light tray, and how many each side has
void DrawHand()
{
	Rect(PX,CAP_Y-16,PW,66,0xffeed8b2);
	Frame(PX,CAP_Y-16,PW,66,0xff7a5a3a,0.8);
	for(int row=0;row<2;row++)
	{
		int s=1;
		if(row==1)s=-1;
		int k=KI(s);
		float y=CAP_Y+1+row*30;
		for(int i=0;i<hand[k];i++)Man(PX+16+i*16,y,s,8,255);
		char b2[16];
		int total=hand[k]+men[k];
		snprintf(b2,16,"%d men",total);
		Text(b2,PX+PW-8-TextLen(b2)*6*1.4,y+5,1.4,0xff5a4030,1.1);
	}
}

void HistText(int j, char* line)
{
	for(int i=0;i<TXTL;i++)
	{
		line[i]=hTxt[j*TXTL+i];
		if(line[i]==0)break;
	}
}

void DrawPanel(int mx, int my)
{
	Text("MORRIS",PX,BY+24,3.2,0xfff0d8a8,2.2);
	char s[64];
	char s2[64];
	Status(s,s2);
	int sc=0xffd8c8b0;
	if(gameOver!=0)sc=0xffffd040;
	Text(s,PX,BY+62,1.8,sc,1.3);
	int c2=0xffe08060;
	if(gameOver!=0)c2=0xffe8d8c0;
	float ts=1.5;
	if(TextLen(s2)>22)ts=33.0/TextLen(s2);
	Text(s2,PX,BY+62+22,ts,c2,1.1);

	int hb=BtnAt(mx,my);
	for(int i=0;i<NBTN;i++)
	{
		float y=BTN_Y+i*BTN_S;
		int bg=0xff3a281a;
		if(i==hb&&dlg==0)bg=0xff5a3e26;
		if(i==B_NEW&&setup!=0)
		{
			bg=0xff2e5a2a;
			if(i==hb&&dlg==0)bg=0xff3e7a38;
		}
		Rect(PX,y,PW,BTN_H,bg);
		Frame(PX,y,PW,BTN_H,0xff7a5a3a,0.8);
		int tc=0xffe8d8c0;
		if(i==B_UNDO&&(hN==0||animOn!=0||setup!=0))tc=0xff806a58;
		Text(BtnText(i),PX+10,y+BTN_H/2+6,1.7,tc,1.2);
	}

	DrawHand();

	int rows=(hN+1)/2;
	int maxL=8;
	int l0=0;
	if(rows>maxL)l0=rows-maxL;
	char line[TXTL];
	char b2[16];
	for(int l=l0;l<rows;l++)
	{
		float y=LIST_Y+(l-l0)*19;
		snprintf(b2,16,"%d.",l+1);
		Text(b2,PX,y,1.4,0xff9a8670,1.0);
		for(int h=0;h<2;h++)
		{
			int q=l*2+h;
			if(q>=hN)break;
			HistText(q,line);
			int col=0xffe8d8c0;
			if(q==hN-1)col=0xffffd040;
			Text(line,PX+34+h*86,y,1.4,col,1.0);
		}
	}
}

// ---------------------------------------------------------------- input

// a human's move: straight away, or after the choice of a man to remove
void TryMove(int from, int to)
{
	if(HasMove(from,to)==0)return;
	if(MillMove(from,to)!=0)
	{
		selFrom=from;
		selTo=to;
		remStep=1;
		return;
	}
	StartMove(FindMove(from,to,-1),0.12);
	ClearSel();
}

void OnPoint(int p)
{
	if(HumanTurn()==0)return;
	if(remStep!=0)
	{
		if(p<0)return;
		int m=FindMove(selFrom,selTo,p);
		if(m!=-1)
		{
			StartMove(m,0);
			ClearSel();
		}
		return;
	}
	if(p<0)
	{
		ClearSel();
		return;
	}
	if(hand[KI(side)]>0)
	{
		TryMove(-1,p);
		return;
	}
	if(Movable(p)!=0)
	{
		if(selFrom==p)selFrom=-1;
		else selFrom=p;
		return;
	}
	if(selFrom>=0)
	{
		TryMove(selFrom,p);
		return;
	}
	ClearSel();
}

void Apply(int i)
{
	if(i==B_WHITE)player[0]=1-player[0];
	if(i==B_BLACK)player[1]=1-player[1];
	if(i==B_LEVEL)level=(level+1)%3;
	if(i==B_FLY)flying=1-flying;
}

void EnterSetup()
{
	NewGame();
	setup=1;
	dlg=0;
}

void OnButton(int i)
{
	if(dlg!=0)return;
	if(i==B_UNDO)
	{
		Undo();
		return;
	}
	if(setup!=0)
	{
		if(i==B_NEW)
		{
			NewGame();
			setup=0;
			return;
		}
		Apply(i);
		return;
	}
	if(gameOver!=0)
	{
		if(i!=B_NEW)Apply(i);
		EnterSetup();
		return;
	}
	dlg=1;
	dlgFor=i;
	ClearSel();
}

void Answer(int yes)
{
	int i=dlgFor;
	dlg=0;
	if(yes==0)return;
	if(i!=B_NEW)Apply(i);
	EnterSetup();
}

#define DLG_X 112
#define DLG_Y 214
#define DLG_W 368
#define DLG_H 150
#define DLG_BW 150
#define DLG_BH 32

int DlgAt(int x, int y)
{
	int by=DLG_Y+DLG_H-DLG_BH-20;
	if(y<by)return -1;
	if(y>=by+DLG_BH)return -1;
	int x0=DLG_X+(DLG_W-DLG_BW*2-20)/2;
	if(x>=x0&&x<x0+DLG_BW)return 1;
	if(x>=x0+DLG_BW+20&&x<x0+DLG_BW*2+20)return 0;
	return -1;
}

void DrawDialog(int mx, int my)
{
	Rect(BX,BY,BW,BW,0x90000000);
	Rect(DLG_X+4,DLG_Y+6,DLG_W,DLG_H,0x60000000);
	Rect(DLG_X,DLG_Y,DLG_W,DLG_H,0xff3a281a);
	Frame(DLG_X,DLG_Y,DLG_W,DLG_H,0xffc8a060,1.2);
	char* q="Change the settings?";
	if(dlgFor==B_NEW)q="Start a new game?";
	TextC(q,DLG_X+DLG_W/2,DLG_Y+34,2.2,0xfff0d8a8,1.6);
	TextC("This ends the game being played.",DLG_X+DLG_W/2,DLG_Y+66,1.5,0xffd8c8b0,1.1);
	int h=DlgAt(mx,my);
	int by=DLG_Y+DLG_H-DLG_BH-20;
	int x0=DLG_X+(DLG_W-DLG_BW*2-20)/2;
	for(int k=0;k<2;k++)
	{
		int yes=1-k;
		float x=x0+k*(DLG_BW+20);
		int bg=0xff4a3220;
		if(h==yes)bg=0xff6a4a2e;
		Rect(x,by,DLG_BW,DLG_BH,bg);
		Frame(x,by,DLG_BW,DLG_BH,0xff9a7a52,0.8);
		if(yes!=0)TextC("End game",x+DLG_BW/2,by+DLG_BH/2,1.7,0xffe8d8c0,1.2);
		else TextC("Keep playing",x+DLG_BW/2,by+DLG_BH/2,1.7,0xffe8d8c0,1.2);
	}
}

void Draw(int mx, int my, float T)
{
	g.rgba32(0xff241a12);
	g.FillRT();
	DrawBoard();
	DrawMen(T,mx,my);
	DrawPanel(mx,my);
	if(dlg!=0)DrawDialog(mx,my);
}

// ---------------------------------------------------------------- main

float winSC=1;

void SetScale(float s)
{
	SC=s;
	if(winSC!=SC)
	{
		wsys.DeleteWindow(mainWin);
		mainWin=wsys.CreateWindow(G_SCREEN_WIDTH*SC,G_SCREEN_HEIGHT*SC,1,1,G_SCREEN_MODE);
		g.SetActiveRT(wsys.GetWindowRT(mainWin));
		winSC=SC;
	}
	g.t_0(0,0);
	g.t_x(SC,0);
	g.t_y(0,SC);
}

int main(int argc, pchar* argv)
{
	for(int i=1;i<argc;i++)
	{
		char* a=argv[i];
		if(a[0]=='-'&&a[1]=='x'&&a[2]=='2'&&a[3]==0)SC=2;
	}
	SetScale(SC);

	pfont=(CFont*)malloc(sizeof(CFont));
	CFontMaker fm;
	fm.Init(*pfont,6);
	MakeLetters(fm);

	InitMorris();
	player[0]=0;
	player[1]=1;
	seed+=int(Time()*1e6);
	NewGame();

	int prevMB=0;
	int prevMX=-1;
	int prevMY=-1;
	int dirty=1;
	float lastPresent=0;
	float lastT=Time();
	while(true)
	{
		float T=Time();

		if(animOn!=0&&dlg!=0)animT0+=T-lastT;   // paused: hold the clock
		lastT=T;
		if(animOn!=0&&dlg==0)
		{
			if(T-animT0>=AnimLen()+0.03)
			{
				DoMove(aMove);
				dirty=1;
			}
		}

		if(setup==0&&dlg==0&&gameOver==0&&animOn==0&&PlayerOf(side)!=0)
		{
			if(thinking==0)
			{
				thinking=1;
				dirty=1;
			}
			else
			{
				int m=Think();
				thinking=0;
				StartMove(m,0.3);
				dirty=1;
			}
		}

		int key;
		int press;
		while(GetKeyEvent(key,press))
		{
			if(press<=0)continue;
			if(dlg!=0)
			{
				if(key==4013||key=='y')Answer(1);
				if(key==1000||key=='n')Answer(0);
				dirty=1;
				continue;
			}
			if(key=='n')OnButton(B_NEW);
			if(key==4013&&setup!=0)OnButton(B_NEW);
			if(key=='u'||key==4008)Undo();
			if(key==1000)ClearSel();
			dirty=1;
		}

		int mx;
		int my;
		int mb;
		GetMouseState(mx,my,mb);
		mx=mx/SC;
		my=my/SC;
		if((mb&1)!=0&&(prevMB&1)==0)
		{
			if(dlg!=0)
			{
				int a=DlgAt(mx,my);
				if(a>=0)Answer(a);
			}
			else
			{
				int bt=BtnAt(mx,my);
				if(bt>=0)OnButton(bt);
				else OnPoint(PtAt(mx,my));
			}
			dirty=1;
		}
		if((mb&4)!=0&&(prevMB&4)==0)
		{
			ClearSel();
			dirty=1;
		}
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)
		{
			if(BtnAt(mx,my)!=BtnAt(prevMX,prevMY))dirty=1;
			if(dlg!=0&&DlgAt(mx,my)!=DlgAt(prevMX,prevMY))dirty=1;
			if(PtAt(mx,my)!=PtAt(prevMX,prevMY))dirty=1;
		}
		prevMB=mb;
		prevMX=mx;
		prevMY=my;

		if(dirty!=0||animOn!=0)
		{
			Draw(mx,my,T);
			Present();
			lastPresent=T;
			dirty=0;
			Wait(0.01);
		}
		else
		{
			Poll();
			SScincEvent ev;
			while(GetScincEvent(ev)){}
			if(T-lastPresent>3)
			{
				wsys.Present(mainWin);
				lastPresent=T;
			}
			Wait(0.03);
		}
	}
	return 0;
}
