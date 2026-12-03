// Reversi (Othello) against the computer, or for two players.
//
//   Scinc reversi.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// Black moves first. A disc must be put where it closes one or more lines
// of the other colour's discs between itself and a disc of its own colour,
// across, down or diagonally; the discs in those lines turn over. A side with
// no such square passes; when neither side can move the game ends, and the
// side with more discs wins.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing) and pauses
// the game meanwhile; ending it goes back to setup.
//
// Mouse: click a square marked with a dot. Keys: N new game, U or
// Backspace undo, H show or hide the legal moves.
//
// The computer searches with alpha-beta (negamax): Easy 2 moves ahead with
// noise, Medium 5, Hard as deep as 3 seconds allow, and Hard plays the last
// 12 moves perfectly, searching to the end of the game. The evaluation
// weighs the squares held (corners most, the squares next to an empty corner
// against), the moves each side has, and late in the game the discs.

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

#include "reversi.h"

// ---------------------------------------------------------------- game

// the moves of the game are the engine's stack (sp), passes included
int hN=0;

int gameOver=0;      // 1: neither side can move
int lastSq=-1;
int passNote=0;      // the side that just passed, 0: none

int player[2];       // [0] Black, [1] White: 0 human, 1 computer
int hints=1;         // dots on the legal squares

int PlayerOf(int s)
{
	if(s>0)return player[0];
	return player[1];
}

// the turning discs of the last move, shown before they settle
int animOn=0;
float animT0=0;
float animDur=0;
int aSq=-1;
int aN=0;
int aFl[40];
int aD[40];          // their distance from the new disc, in squares
int aOld=0;          // their colour before

int thinking=0;

// setup and the confirmation dialog, as in claude/checkers
int setup=1;
int dlg=0;
int dlgFor=-1;

int Max(int a, int b2)
{
	if(a>b2)return a;
	return b2;
}
int Iabs(int x)
{
	if(x<0)return -x;
	return x;
}

void LastMove()
{
	lastSq=-1;
	for(int i=sp-1;i>=0;i--)
	{
		if(uSq[i]!=PASS)
		{
			lastSq=uSq[i];
			return;
		}
	}
}

// after a move: a side with no move passes; neither: the game is over
void AfterMove()
{
	passNote=0;
	gameOver=0;
	if(Gen(side,UIPLY)>0)return;
	if(Gen(-side,UIPLY)==0)
	{
		gameOver=1;
		return;
	}
	passNote=side;
	if(sp<MAXSTK-MAXPLY-2)
	{
		Make(PASS);
		hN++;
	}
	Gen(side,UIPLY);
}

void NewGame()
{
	SetStart();
	hN=0;
	gameOver=0;
	passNote=0;
	animOn=0;
	thinking=0;
	LastMove();
	AfterMove();
}

// puts a disc on sq for the side to move, and shows the discs turning
void DoMove(int sq, int anim)
{
	if(sp>=MAXSTK-MAXPLY-2)return;
	Make(sq);
	hN++;
	aSq=sq;
	aN=Flipped();
	if(aN>40)aN=40;
	int md=0;
	for(int i=0;i<aN;i++)
	{
		int f=FlippedSq(i);
		aFl[i]=f;
		aD[i]=Max(Iabs(RowOf(f)-RowOf(sq)),Iabs(ColOf(f)-ColOf(sq)));
		if(aD[i]>md)md=aD[i];
	}
	aOld=side;     // the side now to move had those discs
	animOn=anim;
	animT0=Time();
	animDur=0.12+md*0.07+0.24;
	LastMove();
	AfterMove();
}

void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(animOn!=0)return;
	if(hN==0)return;
	// back to a human's turn with a move to make, unless the computer plays
	// both sides
	Unmake();
	hN--;
	while(hN>0)
	{
		int back=0;
		if(Gen(side,UIPLY)==0)back=1;
		if(player[0]+player[1]<2&&PlayerOf(side)!=0)back=1;
		if(back==0)break;
		Unmake();
		hN--;
	}
	gameOver=0;
	passNote=0;
	thinking=0;
	LastMove();
	Gen(side,UIPLY);
}

// ---------------------------------------------------------------- layout

#define SQ 64
#define BX 40
#define BY 44
#define PX 594
#define PW 206
#define BTN_Y 140
#define BTN_H 28
#define BTN_S 34
#define NBTN 6
#define CNT_Y 350
#define LIST_Y 448

float SqX(int sq)
{
	return BX+ColOf(sq)*SQ+SQ/2;
}
float SqY(int sq)
{
	return BY+RowOf(sq)*SQ+SQ/2;
}
int SqAt(int x, int y)
{
	if(x<BX)return -1;
	if(y<BY)return -1;
	int c=(x-BX)/SQ;
	int r=(y-BY)/SQ;
	if(c>7)return -1;
	if(r>7)return -1;
	return Sq(r,c);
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

void Line(float x0, float y0, float x1, float y1, int c, float r)
{
	g.clear();
	g.M(x0,y0);
	g.L(x1,y1);
	g.fin();
	g.rgba32(c);
	Stroke(r,r*2);
}

// a disc of colour s (1 black, -1 white), radius r, opacity a 0..255
void Disc(float x, float y, int s, float r, int a)
{
	if(r<=0.5)return;
	int al=a<<24;
	Circle(x+1.5,y+3,0,r,2,((a*90/255)<<24));
	if(s>0)
	{
		Circle(x,y,0,r,1,al|0x101010);
		Circle(x,y,r*0.78,0.7,1.2,al|0x3a3a3a);
		Circle(x-r*0.32,y-r*0.36,0,r*0.18,r*0.3,((a*70/255)<<24)|0xffffff);
	}
	else
	{
		Circle(x,y,0,r,1,al|0xf2efe6);
		Circle(x,y,r-0.6,0.8,1,al|0xa8a296);
		Circle(x,y,r*0.78,0.7,1.2,al|0xd4cfc4);
		Circle(x-r*0.32,y-r*0.36,0,r*0.18,r*0.3,((a*160/255)<<24)|0xffffff);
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

int LegalUI(int sq)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		if(mv[UIPLY*MAXM+i]==sq)return 1;
	}
	return 0;
}

#define DISC_R 26

void DrawBoard(float T, int mx, int my)
{
	Rect(BX-22,BY-22,8*SQ+44,8*SQ+44,0xff3c2a1c);
	Rect(BX-3,BY-3,8*SQ+6,8*SQ+6,0xff10261a);
	Rect(BX,BY,8*SQ,8*SQ,0xff2f7a4c);
	for(int i=1;i<8;i++)
	{
		Line(BX+i*SQ,BY,BX+i*SQ,BY+8*SQ,0xff1b4d2f,1.0);
		Line(BX,BY+i*SQ,BX+8*SQ,BY+i*SQ,0xff1b4d2f,1.0);
	}
	// the four dots that mark the centre and the corner regions
	Circle(BX+2*SQ,BY+2*SQ,0,3,1,0xff1b4d2f);
	Circle(BX+6*SQ,BY+2*SQ,0,3,1,0xff1b4d2f);
	Circle(BX+2*SQ,BY+6*SQ,0,3,1,0xff1b4d2f);
	Circle(BX+6*SQ,BY+6*SQ,0,3,1,0xff1b4d2f);
	char b2[4];
	b2[1]=0;
	for(int i=0;i<8;i++)
	{
		b2[0]='a'+i;
		TextC(b2,BX+i*SQ+SQ/2,BY+8*SQ+11,1.5,0xffd8c0a0,1.1);
		TextC(b2,BX+i*SQ+SQ/2,BY-11,1.5,0xffd8c0a0,1.1);
		b2[0]='1'+i;
		TextC(b2,BX-11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
		TextC(b2,BX+8*SQ+11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
	}
	if(lastSq>=0)Rect(SqX(lastSq)-SQ/2+1,SqY(lastSq)-SQ/2+1,SQ-1,SQ-1,0x40f0d040);

	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			int sq=Sq(r,c);
			int p=b[sq];
			if(p==0)continue;
			float x=SqX(sq);
			float y=SqY(sq);
			if(animOn!=0)
			{
				float u=(T-animT0)/0.12;
				if(sq==aSq)
				{
					// the new disc grows into place
					if(u>1)u=1;
					Disc(x,y,p,DISC_R*(0.5+0.5*u),255);
					continue;
				}
				int k=-1;
				for(int i=0;i<aN;i++)
				{
					if(aFl[i]==sq)k=i;
				}
				if(k>=0)
				{
					// turns over: shrinks in its old colour, grows in the new
					float v=(T-animT0-0.06-aD[k]*0.07)/0.22;
					if(v<0)v=0;
					if(v>1)v=1;
					if(v<0.5)Disc(x,y,aOld,DISC_R*(1-2*v),255);
					else Disc(x,y,p,DISC_R*(2*v-1),255);
					continue;
				}
			}
			Disc(x,y,p,DISC_R,255);
		}
	}
	if(lastSq>=0&&animOn==0)
	{
		int mc=0xc0e03020;
		Circle(SqX(lastSq),SqY(lastSq),0,3.5,1,mc);
	}

	if(HumanTurn()!=0)
	{
		int hs=SqAt(mx,my);
		int n=mvN[UIPLY];
		for(int i=0;i<n;i++)
		{
			int sq=mv[UIPLY*MAXM+i];
			if(sq==hs)Disc(SqX(sq),SqY(sq),side,DISC_R,110);
			else if(hints!=0)
			{
				int dc=0x90101010;
				if(side<0)dc=0xb0f2efe6;
				Circle(SqX(sq),SqY(sq),0,5,1.5,dc);
			}
		}
	}
}

// ---------------------------------------------------------------- panel

#define B_NEW 0
#define B_UNDO 1
#define B_BLACK 2
#define B_WHITE 3
#define B_LEVEL 4
#define B_HINTS 5

char* BtnText(int i)
{
	if(i==B_NEW)
	{
		if(setup!=0)return "Start game";
		return "New game";
	}
	if(i==B_UNDO)return "Undo";
	if(i==B_BLACK)
	{
		if(player[0]==0)return "Black: Human";
		return "Black: Computer";
	}
	if(i==B_WHITE)
	{
		if(player[1]==0)return "White: Human";
		return "White: Computer";
	}
	if(i==B_LEVEL)
	{
		if(level==0)return "Level: Easy";
		if(level==1)return "Level: Medium";
		return "Level: Hard";
	}
	if(hints!=0)return "Show moves: On";
	return "Show moves: Off";
}

void Status(char* s, char* s2)
{
	s2[0]=0;
	if(setup!=0)
	{
		snprintf(s,64,"Set up, then Start");
		return;
	}
	int nb=Count(1);
	int nw=Count(-1);
	if(gameOver!=0)
	{
		if(nb>nw)snprintf(s,64,"Black wins");
		else if(nw>nb)snprintf(s,64,"White wins");
		else snprintf(s,64,"Draw");
		snprintf(s2,64,"%d to %d",Max(nb,nw),nb+nw-Max(nb,nw));
		return;
	}
	if(thinking!=0)snprintf(s,64,"Computer thinks...");
	else if(side>0)snprintf(s,64,"Black to move");
	else snprintf(s,64,"White to move");
	if(passNote>0)snprintf(s2,64,"Black can't move: passes");
	if(passNote<0)snprintf(s2,64,"White can't move: passes");
}

void MoveName(int j, char* t)
{
	int sq=uSq[j];
	if(sq==PASS)
	{
		snprintf(t,8,"pass");
		return;
	}
	t[0]='a'+ColOf(sq);
	t[1]='1'+RowOf(sq);
	t[2]=0;
}

void DrawPanel(int mx, int my)
{
	Text("REVERSI",PX,BY+24,3.2,0xfff0d8a8,2.2);
	char s[64];
	char s2[64];
	Status(s,s2);
	int sc=0xffd8c8b0;
	if(gameOver!=0)sc=0xffffd040;
	Text(s,PX,BY+62,1.8,sc,1.3);
	int c2=0xffe08060;
	if(gameOver!=0)c2=0xffe8d8c0;
	Text(s2,PX,BY+62+22,1.5,c2,1.1);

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

	// the discs each side has, on a piece of the board; a ring marks the
	// side to move
	Rect(PX,CNT_Y,PW,72,0xff2f7a4c);
	Frame(PX,CNT_Y,PW,72,0xff7a5a3a,0.8);
	char b2[16];
	for(int k=0;k<2;k++)
	{
		int s0=1;
		if(k==1)s0=-1;
		float x=PX+32+k*100;
		float y=CNT_Y+36;
		if(setup==0&&gameOver==0&&side==s0)Circle(x,y,DISC_R-2,1.6,1.2,0xffffd040);
		Disc(x,y,s0,DISC_R-6,255);
		snprintf(b2,16,"%d",Count(s0));
		Text(b2,x+33,y+9,2.6,0xfff0e8d8,1.8);
	}

	// the moves so far, a row per pair (Black, White); the last rows fit
	int rows=(hN+1)/2;
	int maxL=7;
	int l0=0;
	if(rows>maxL)l0=rows-maxL;
	char t[8];
	for(int l=l0;l<rows;l++)
	{
		float y=LIST_Y+(l-l0)*19;
		snprintf(b2,16,"%d.",l+1);
		Text(b2,PX,y,1.4,0xff9a8670,1.0);
		for(int h=0;h<2;h++)
		{
			int q=l*2+h;
			if(q>=hN)break;
			MoveName(q,t);
			int col=0xffe8d8c0;
			if(uSq[q]==PASS)col=0xffa89480;
			if(q==hN-1)col=0xffffd040;
			Text(t,PX+40+h*82,y,1.4,col,1.0);
		}
	}
}

// ---------------------------------------------------------------- input

void OnSquare(int sq)
{
	if(HumanTurn()==0)return;
	if(sq<0)return;
	if(LegalUI(sq)==0)return;
	DoMove(sq,1);
}

void Apply(int i)
{
	if(i==B_BLACK)player[0]=1-player[0];
	if(i==B_WHITE)player[1]=1-player[1];
	if(i==B_LEVEL)level=(level+1)%3;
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
	if(i==B_HINTS)
	{
		hints=1-hints;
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
	Rect(BX,BY,8*SQ,8*SQ,0x90000000);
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
	DrawBoard(T,mx,my);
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

	InitReversi();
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
			if(T-animT0>=animDur+0.03)
			{
				animOn=0;
				dirty=1;
			}
		}

		// the computer's turn: show "thinking" for a frame, then search
		if(setup==0&&dlg==0&&gameOver==0&&animOn==0&&PlayerOf(side)!=0)
		{
			if(thinking==0)
			{
				thinking=1;
				dirty=1;
			}
			else
			{
				float t0=Time();
				int m=Think();
				thinking=0;
				// a quick answer still takes a moment, to be seen coming
				while(Time()-t0<0.25)
				{
					Poll();
					Wait(0.02);
				}
				if(m!=PASS)DoMove(m,1);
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
			if(key==4013&&setup!=0)OnButton(B_NEW);   // Enter starts
			if(key=='u'||key==4008)Undo();
			if(key=='h')hints=1-hints;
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
				else OnSquare(SqAt(mx,my));
			}
			dirty=1;
		}
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)
		{
			if(BtnAt(mx,my)!=BtnAt(prevMX,prevMY))dirty=1;
			if(dlg!=0&&DlgAt(mx,my)!=DlgAt(prevMX,prevMY))dirty=1;
			if(SqAt(mx,my)!=SqAt(prevMX,prevMY))dirty=1;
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
