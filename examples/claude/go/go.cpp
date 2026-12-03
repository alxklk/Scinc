// Go on a 9x9, 13x13 or 19x19 board, against the computer or for two
// players.
//
//   Scinc go.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// Rules: Black plays first; a stone or a string of stones with no empty
// point next to it (no liberty) is taken off the board; a move that would
// leave the own string without liberties is not allowed unless it takes
// something; the simple ko rule (a single stone just taken can't be taken
// back at once). Passing is a move; after two passes in a row the game is
// scored. Area scoring: each side counts its stones on the board and the
// empty points it surrounds; White adds a komi of 7.5.
//
// Scoring: after the two passes the computer guesses which stones are dead
// (they are shown faded); click a string to change its state, then press
// Accept score. Undo goes back to the game.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing).
//
// Mouse: click a point. Keys: N new game, U or Backspace undo, P pass.
//
// The computer runs a Monte Carlo tree search: it plays the game out at
// random from the position thousands of times and prefers the moves that
// win most often, learning faster with RAVE (a move good later in the
// simulation is probably good now too). Easy runs 400 simulations, Medium
// 2 s, Hard 5 s. It is a modest player, best on 9x9; on the big boards it
// has far fewer simulations per point.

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

float SC=1;

#include "go.h"

// ---------------------------------------------------------------- game

#define MAXH 800
int hMove[MAXH];        // the moves so far (points, or PASS)
int hN=0;

int size=9;             // the board size chosen
int scoring=0;          // after two passes: marking dead stones
int gameOver=0;         // 0 playing, 1 scored, 2 resigned
int winner=0;
float margin=0;         // the score difference, for the winner
int player[3];          // [BLACK], [WHITE]: 0 human, 1 computer
int thinking=0;
float estimate=-1;      // the computer's last win estimate, -1: none

// a note shown for a moment: why a click did nothing
char* note="";
float noteT=-10;

// stones just taken, fading out
int fadeP[MAXP];
int fadeC[MAXP];
int fadeN=0;
float fadeT0=-10;
int before[MAXP];

int setup=1;
int dlg=0;
int dlgFor=-1;

int PlayerOf(int s)
{
	return player[s];
}

void Replay()
{
	SetSize(size);
	for(int i=0;i<hN;i++)Play(hMove[i]);
	ClearDead();
}

void NewGame()
{
	hN=0;
	Replay();
	scoring=0;
	gameOver=0;
	winner=0;
	thinking=0;
	estimate=-1;
	fadeN=0;
}

void Finish()
{
	AreaScore();
	float d=scB-scW-komi;
	gameOver=1;
	scoring=0;
	winner=BLACK;
	margin=d;
	if(d<0)
	{
		winner=WHITE;
		margin=-d;
	}
}

void DoMove(int m)
{
	if(hN>=MAXH)return;
	for(int k=0;k<N*N;k++)before[pts[k]]=bd[pts[k]];
	hMove[hN]=m;
	hN++;
	Play(m);
	fadeN=0;
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		if(IsStone(before[p])!=0&&bd[p]==EMPTY)
		{
			fadeP[fadeN]=p;
			fadeC[fadeN]=before[p];
			fadeN++;
		}
	}
	fadeT0=Time();
	if(passes>=2)
	{
		// both passed: which stones are dead?
		GuessDead();
		AreaScore();
		scoring=1;
		if(player[BLACK]!=0&&player[WHITE]!=0)Finish();
	}
}

void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(hN==0)return;
	hN--;
	if(player[BLACK]+player[WHITE]<2)
	{
		// back to a human's turn
		while(hN>0)
		{
			int s=BLACK;
			if((hN&1)!=0)s=WHITE;
			if(player[s]==0)break;
			hN--;
		}
	}
	Replay();
	scoring=0;
	gameOver=0;
	thinking=0;
	fadeN=0;
}

// ---------------------------------------------------------------- layout

#define BX 40
#define BY 44
#define BS 512          // the board's size on screen
#define PX 594
#define PW 206
#define BTN_Y 140
#define BTN_H 28
#define BTN_S 34
#define NBTN 7
#define TRAY_Y 412
#define LIST_Y 492

float Cell()
{
	return BS*1.0/N;
}
float PtX(int p)
{
	return BX+(ColOf(p)+0.5)*Cell();
}
float PtY(int p)
{
	return BY+(RowOf(p)+0.5)*Cell();
}
int PtAt(int x, int y)
{
	float cs=Cell();
	float fc=(x-BX)/cs;
	float fr=(y-BY)/cs;
	if(fc<0||fr<0)return -1;
	int c=int(fc);
	int r=int(fr);
	if(c>=N||r>=N)return -1;
	return Pt(r,c);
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

// a point's name: columns A..T without I, rows from the bottom
void PtName(int p, char* s)
{
	if(p==PASS)
	{
		snprintf(s,8,"pass");
		return;
	}
	int c=ColOf(p);
	int ch='A'+c;
	if(c>=8)ch++;
	s[0]=ch;
	int r=N-RowOf(p);
	if(r>=10)
	{
		s[1]='1';
		s[2]='0'+r-10;
		s[3]=0;
	}
	else
	{
		s[1]='0'+r;
		s[2]=0;
	}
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

// a stone of colour c, radius rad, opacity a (0..255)
void Stone(float x, float y, int c, float rad, int a)
{
	int al=a<<24;
	Circle(x+rad*0.08,y+rad*0.12,0,rad*0.95,rad*0.15,(a*80/255)<<24);
	if(c==BLACK)
	{
		Circle(x,y,0,rad-0.8,1.2,al|0x1c1b1a);
		Circle(x-rad*0.3,y-rad*0.32,0,rad*0.2,rad*0.4,((a*70/255)<<24)|0xffffff);
	}
	else
	{
		Circle(x,y,0,rad-0.8,1.2,al|0xd8d4cc);
		Circle(x-rad*0.15,y-rad*0.18,0,rad*0.6,rad*0.3,al|0xf8f6f0);
		Circle(x,y,rad-0.8,0.5,1,((a*120/255)<<24)|0x6a6660);
	}
}

int IsStar(int r, int c)
{
	int e=3;
	if(N<13)e=2;
	int ok=0;
	if(r==e||r==N-1-e||r==N/2)ok++;
	if(c==e||c==N-1-e||c==N/2)ok++;
	if(ok<2)return 0;
	if(N==13)
	{
		// corners and the centre only
		if(r==N/2&&c!=N/2)return 0;
		if(c==N/2&&r!=N/2)return 0;
	}
	if(N==9)
	{
		if(r==N/2&&c!=N/2)return 0;
		if(c==N/2&&r!=N/2)return 0;
	}
	return 1;
}

int HumanTurn()
{
	if(setup!=0)return 0;
	if(dlg!=0)return 0;
	if(gameOver!=0)return 0;
	if(scoring!=0)return 0;
	if(PlayerOf(side)!=0)return 0;
	return 1;
}

void DrawBoard(float T, int mx, int my)
{
	Rect(BX-22,BY-22,BS+44,BS+44,0xff3c2a1c);
	Rect(BX-4,BY-4,BS+8,BS+8,0xffd6a75e);
	Rect(BX,BY,BS,BS,0xffdcae66);
	float cs=Cell();
	float x0=BX+cs/2;
	float x1=BX+BS-cs/2;
	float y0=BY+cs/2;
	float y1=BY+BS-cs/2;
	float lw=0.85;
	if(N>13)lw=0.75;
	for(int i=0;i<N;i++)
	{
		float v=BX+(i+0.5)*cs;
		Line(v,y0,v,y1,0xff3a2a18,lw);
	}
	for(int i=0;i<N;i++)
	{
		float v=BY+(i+0.5)*cs;
		Line(x0,v,x1,v,0xff3a2a18,lw);
	}
	for(int r=0;r<N;r++)
	{
		for(int c=0;c<N;c++)
		{
			if(IsStar(r,c)!=0)Circle(BX+(c+0.5)*cs,BY+(r+0.5)*cs,0,cs*0.07+0.6,1,0xff3a2a18);
		}
	}
	// coordinates
	char b2[4];
	float ts=1.4;
	if(N>13)ts=1.2;
	for(int i=0;i<N;i++)
	{
		int ch='A'+i;
		if(i>=8)ch++;
		b2[0]=ch;
		b2[1]=0;
		TextC(b2,BX+(i+0.5)*cs,BY+BS+12,ts,0xffd8c0a0,1.1);
		TextC(b2,BX+(i+0.5)*cs,BY-12,ts,0xffd8c0a0,1.1);
		int r=N-i;
		if(r>=10)
		{
			b2[0]='1';
			b2[1]='0'+r-10;
			b2[2]=0;
		}
		else
		{
			b2[0]='0'+r;
			b2[1]=0;
		}
		TextC(b2,BX-12,BY+(i+0.5)*cs,ts,0xffd8c0a0,1.1);
		TextC(b2,BX+BS+12,BY+(i+0.5)*cs,ts,0xffd8c0a0,1.1);
	}

	float rad=cs*0.47;
	int showOwn=0;
	if(scoring!=0||gameOver==1)showOwn=1;
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		int v=bd[p];
		if(IsStone(v)==0)continue;
		int a=255;
		if(showOwn!=0&&dead[p]!=0)a=110;
		Stone(PtX(p),PtY(p),v,rad,a);
	}
	// stones just taken fade out
	float ft=(T-fadeT0)/0.35;
	if(ft<1)
	{
		int a=int(255*(1-ft));
		for(int i=0;i<fadeN;i++)Stone(PtX(fadeP[i]),PtY(fadeP[i]),fadeC[i],rad,a);
	}
	// the last move
	if(lastMove!=PASS&&hN>0&&showOwn==0)
	{
		int c=0xffe8e4dc;
		if(bd[lastMove]==WHITE)c=0xff2a2826;
		Circle(PtX(lastMove),PtY(lastMove),rad*0.38,cs*0.035+0.5,1,c);
	}
	// the ko point
	if(ko!=0&&showOwn==0&&gameOver==0)
	{
		float h=cs*0.22;
		Frame(PtX(ko)-h,PtY(ko)-h,h*2,h*2,0xc0302018,0.9);
	}
	// territory: small squares of the owner's colour
	if(showOwn!=0)
	{
		for(int k=0;k<N*N;k++)
		{
			int p=pts[k];
			int o=own[p];
			if(o==0)continue;
			if(IsStone(bd[p])!=0&&dead[p]==0)continue;
			float h=cs*0.16;
			int c=0xff1c1b1a;
			if(o==WHITE)c=0xfff4f2ec;
			Rect(PtX(p)-h,PtY(p)-h,h*2,h*2,c);
		}
	}
	// where a click would play
	if(HumanTurn()!=0)
	{
		int p=PtAt(mx,my);
		if(p>=0)
		{
			if(Legal(p,side)!=0)Stone(PtX(p),PtY(p),side,rad,110);
		}
	}
}

// ---------------------------------------------------------------- panel

#define B_NEW 0
#define B_UNDO 1
#define B_PASS 2
#define B_BLACK 3
#define B_WHITE 4
#define B_LEVEL 5
#define B_SIZE 6

char* BtnText(int i)
{
	if(i==B_NEW)
	{
		if(setup!=0)return "Start game";
		return "New game";
	}
	if(i==B_UNDO)return "Undo";
	if(i==B_PASS)
	{
		if(scoring!=0)return "Accept score";
		return "Pass";
	}
	if(i==B_BLACK)
	{
		if(player[BLACK]==0)return "Black: Human";
		return "Black: Computer";
	}
	if(i==B_WHITE)
	{
		if(player[WHITE]==0)return "White: Human";
		return "White: Computer";
	}
	if(i==B_LEVEL)
	{
		if(level==0)return "Level: Easy";
		if(level==1)return "Level: Medium";
		return "Level: Hard";
	}
	if(size==9)return "Board: 9x9";
	if(size==13)return "Board: 13x13";
	return "Board: 19x19";
}

int BtnDim(int i)
{
	if(i==B_UNDO)
	{
		if(hN==0||setup!=0)return 1;
	}
	if(i==B_PASS)
	{
		if(scoring!=0)return 0;
		if(HumanTurn()==0)return 1;
	}
	return 0;
}

void Status(char* s, char* s2, float T)
{
	s2[0]=0;
	if(setup!=0)
	{
		snprintf(s,64,"Set up, then Start");
		return;
	}
	if(gameOver==1)
	{
		if(winner==BLACK)snprintf(s,64,"Black wins");
		else snprintf(s,64,"White wins");
		snprintf(s2,64,"by %.1f points",margin);
		return;
	}
	if(gameOver==2)
	{
		if(winner==BLACK)snprintf(s,64,"Black wins");
		else snprintf(s,64,"White wins");
		snprintf(s2,64,"the computer resigned");
		return;
	}
	if(scoring!=0)
	{
		snprintf(s,64,"Both passed");
		snprintf(s2,64,"Click dead stones, then Accept");
		return;
	}
	if(thinking!=0)snprintf(s,64,"Computer thinks...");
	else if(side==BLACK)snprintf(s,64,"Black to move");
	else snprintf(s,64,"White to move");
	if(T-noteT<2.5)
	{
		snprintf(s2,64,"%s",note);
		return;
	}
	if(hN>0&&hMove[hN-1]==PASS)
	{
		if(side==BLACK)snprintf(s2,64,"White passed");
		else snprintf(s2,64,"Black passed");
		return;
	}
	if(estimate>=0)snprintf(s2,64,"computer's chances: %d%%",int(estimate*100+0.5));
}

void DrawTray()
{
	Rect(PX,TRAY_Y-20,PW,72,0xffdcae66);
	Frame(PX,TRAY_Y-20,PW,72,0xff7a5a3a,0.8);
	char b2[48];
	for(int row=0;row<2;row++)
	{
		int c=BLACK;
		if(row==1)c=WHITE;
		float y=TRAY_Y-2+row*28;
		Stone(PX+18,y,c,10,255);
		if(scoring!=0||gameOver==1)
		{
			float sc=scB;
			if(c==WHITE)sc=scW+komi;
			if(c==WHITE)snprintf(b2,48,"%d + %.1f = %.1f",scW,komi,sc);
			else snprintf(b2,48,"%d points",scB);
		}
		else
		{
			if(c==WHITE)snprintf(b2,48,"took %d   komi %.1f",caps[c],komi);
			else snprintf(b2,48,"took %d",caps[c]);
		}
		Text(b2,PX+36,y+6,1.5,0xff3a2a18,1.1);
	}
}

void DrawPanel(int mx, int my, float T)
{
	Text("GO",PX,BY+24,3.2,0xfff0d8a8,2.2);
	char s[64];
	char s2[64];
	Status(s,s2,T);
	int sc=0xffd8c8b0;
	if(gameOver!=0)sc=0xffffd040;
	Text(s,PX,BY+62,1.8,sc,1.3);
	float ts=1.5;
	if(TextLen(s2)>22)ts=33.0/TextLen(s2);
	Text(s2,PX,BY+84,ts,0xffe8d8c0,1.1);

	int hb=BtnAt(mx,my);
	for(int i=0;i<NBTN;i++)
	{
		float y=BTN_Y+i*BTN_S;
		int bg=0xff3a281a;
		if(i==hb&&dlg==0)bg=0xff5a3e26;
		int hi=0;
		if(i==B_NEW&&setup!=0)hi=1;
		if(i==B_PASS&&scoring!=0)hi=1;
		if(hi!=0)
		{
			bg=0xff2e5a2a;
			if(i==hb&&dlg==0)bg=0xff3e7a38;
		}
		Rect(PX,y,PW,BTN_H,bg);
		Frame(PX,y,PW,BTN_H,0xff7a5a3a,0.8);
		int tc=0xffe8d8c0;
		if(BtnDim(i)!=0)tc=0xff806a58;
		Text(BtnText(i),PX+10,y+BTN_H/2+6,1.7,tc,1.2);
	}

	DrawTray();

	// the moves, a row per pair; the last rows fit
	int rows=(hN+1)/2;
	int maxL=5;
	int l0=0;
	if(rows>maxL)l0=rows-maxL;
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
			// the point's name in the board size of the game
			PtName(hMove[q],b2);
			int col=0xffe8d8c0;
			if(q==hN-1)col=0xffffd040;
			Text(b2,PX+44+h*80,y,1.4,col,1.0);
		}
	}
}

// ---------------------------------------------------------------- input

void Note(char* s)
{
	note=s;
	noteT=Time();
}

void OnPoint(int p)
{
	if(scoring!=0&&dlg==0)
	{
		if(p>=0)
		{
			ToggleDead(p);
			AreaScore();
		}
		return;
	}
	if(HumanTurn()==0)return;
	if(p<0)return;
	if(bd[p]!=EMPTY)return;
	if(p==ko)
	{
		Note("ko: take back elsewhere first");
		return;
	}
	if(Legal(p,side)==0)
	{
		Note("no liberty there");
		return;
	}
	DoMove(p);
}

void Apply(int i)
{
	if(i==B_BLACK)player[BLACK]=1-player[BLACK];
	if(i==B_WHITE)player[WHITE]=1-player[WHITE];
	if(i==B_LEVEL)level=(level+1)%3;
	if(i==B_SIZE)
	{
		if(size==9)size=13;
		else if(size==13)size=19;
		else size=9;
	}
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
	if(i==B_PASS)
	{
		if(scoring!=0)
		{
			Finish();
			return;
		}
		if(HumanTurn()!=0)DoMove(PASS);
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
		NewGame();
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
	Rect(BX,BY,BS,BS,0x90000000);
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
	DrawPanel(mx,my,T);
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

	player[0]=0;
	player[BLACK]=0;
	player[WHITE]=1;
	seed+=int(Time()*1e6);
	NewGame();

	int prevMB=0;
	int prevMX=-1;
	int prevMY=-1;
	int dirty=1;
	float lastPresent=0;
	while(true)
	{
		float T=Time();

		// the computer's turn: show "thinking" for a frame, then search
		if(setup==0&&dlg==0&&gameOver==0&&scoring==0&&PlayerOf(side)!=0)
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
				estimate=winRate;
				if(m<0)
				{
					gameOver=2;
					winner=3-side;
				}
				else DoMove(m);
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
			if(key=='p')OnButton(B_PASS);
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
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)
		{
			if(BtnAt(mx,my)!=BtnAt(prevMX,prevMY))dirty=1;
			if(dlg!=0&&DlgAt(mx,my)!=DlgAt(prevMX,prevMY))dirty=1;
			if(PtAt(mx,my)!=PtAt(prevMX,prevMY))dirty=1;
		}
		prevMB=mb;
		prevMX=mx;
		prevMY=my;
		if(T-fadeT0<0.4)dirty=1;
		if(T-noteT<2.6&&T-noteT>2.4)dirty=1;

		if(dirty!=0)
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
