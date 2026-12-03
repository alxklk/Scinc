// Gomoku (five in a row) on a 15x15 board, against the computer or for two
// players.
//
//   Scinc gomoku.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// Black moves first; the players take turns putting a stone on an empty
// point. Five stones of one colour in a row, across, down or diagonally,
// win. Rules: Freestyle, where five or more in a row win, or Exactly five,
// where a line of six or more (an overline) doesn't count. A full board
// with no five is a draw.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing) and pauses
// the game meanwhile; ending it goes back to setup.
//
// Mouse: click a point. Keys: N new game, U or Backspace undo.
//
// The computer scores every line of five points by the stones in it, tries
// only the points near stones, and searches the best of them with
// alpha-beta. A move that wins at once is always played, and a five the
// other side could make next is always blocked. Easy looks 2 moves ahead
// with noise, Medium 4, Hard as deep as 2.5 seconds allow.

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

#include "gomoku.h"

// ---------------------------------------------------------------- game

int hMove[NN];       // the moves so far
int hN=0;

int gameOver=0;      // 0 playing, 1 won (winner), 2 drawn (the board is full)
int winner=0;
int winA=-1;         // the ends of the winning line
int winB=-1;
int overline=0;      // the last move made six or more, which doesn't count

int player[2];       // [0] Black, [1] White: 0 human, 1 computer

int PlayerOf(int s)
{
	if(s>0)return player[0];
	return player[1];
}

int thinking=0;      // 1: the "thinking" frame is shown, search next

// setup and the confirmation dialog, as in claude/checkers
int setup=1;
int dlg=0;
int dlgFor=-1;

void NewGame()
{
	ClearBoard();
	hN=0;
	gameOver=0;
	winner=0;
	winA=-1;
	winB=-1;
	overline=0;
	thinking=0;
}

// puts a stone of the side to move on p
void DoMove(int p)
{
	if(p<0||b[p]!=0)return;
	int won=Five(p,side);
	overline=0;
	if(won==0&&exact!=0)overline=Overline(p,side);
	Place(p,side);
	hMove[hN]=p;
	hN++;
	if(won!=0)
	{
		gameOver=1;
		winner=side;
		winA=fiveA;
		winB=fiveB;
	}
	else if(stones>=NN)gameOver=2;
	side=-side;
}

void UndoOne()
{
	if(hN==0)return;
	hN--;
	Remove(hMove[hN]);
	side=-side;
}

// takes back the last move of a human, and the computer's replies after it
void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(hN==0)return;
	UndoOne();
	if(player[0]+player[1]<2)
	{
		while(hN>0&&PlayerOf(side)!=0)UndoOne();
	}
	gameOver=0;
	winA=-1;
	winB=-1;
	overline=0;
	thinking=0;
}

// ---------------------------------------------------------------- layout

#define BX 30          // the wooden board
#define BY 30
#define BS 540
#define GX 69          // the first line
#define GY 69
#define ST 33          // between lines
#define PX 594
#define PW 206
#define BTN_Y 140
#define BTN_H 28
#define BTN_S 34
#define NBTN 6
#define LIST_Y 372

float PtX(int p)
{
	return GX+(p%BN)*ST;
}
float PtY(int p)
{
	return GY+(p/BN)*ST;
}
// the point under (x, y), or -1
int PtAt(int x, int y)
{
	int c=(x-GX+ST/2+ST)/ST-1;
	int r=(y-GY+ST/2+ST)/ST-1;
	if(c<0||c>=BN||r<0||r>=BN)return -1;
	return r*BN+c;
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

// a point's name: column a..o, row 1..15 from the bottom
void PtName(int p, char* s)
{
	s[0]='a'+p%BN;
	int row=BN-p/BN;
	if(row>=10)
	{
		s[1]='1';
		s[2]='0'+row-10;
		s[3]=0;
	}
	else
	{
		s[1]='0'+row;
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

// centred on (cx, cy)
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

// a stone of colour s at (x, y); a: opacity 0..255
void Stone(float x, float y, int s, int a)
{
	float R=15;
	int al=a<<24;
	Circle(x+1.5,y+2.5,0,R-2,3,((a*90/255)<<24));
	if(s>0)
	{
		Circle(x,y,0,R,1,al|0x1c1c1e);
		Circle(x,y,R-3,2.5,3,al|0x0a0a0a);
		Circle(x-R*0.35,y-R*0.38,0,R*0.12,R*0.5,((a*70/255)<<24)|0xffffff);
	}
	else
	{
		Circle(x,y,0,R,1,al|0xf2efe6);
		Circle(x,y,R-0.6,0.7,1,al|0x8c887c);
		Circle(x+R*0.2,y+R*0.25,R*0.5,R*0.25,R*0.4,((a*40/255)<<24)|0x6a6458);
		Circle(x-R*0.3,y-R*0.35,0,R*0.15,R*0.5,((a*220/255)<<24)|0xffffff);
	}
}

int HumanTurn()
{
	if(setup!=0)return 0;
	if(dlg!=0)return 0;
	if(gameOver!=0)return 0;
	if(PlayerOf(side)!=0)return 0;
	return 1;
}

void DrawBoard(int mx, int my)
{
	Rect(BX+4,BY+6,BS,BS,0x60000000);
	Rect(BX,BY,BS,BS,0xffd9ac62);
	// a little grain
	for(int i=0;i<27;i++)
	{
		float y=BY+i*20+(i*7)%11;
		Rect(BX,y,BS,3,0x0b603010);
	}
	Frame(BX,BY,BS,BS,0xff8a5a28,1.0);
	g.clear();
	for(int i=0;i<BN;i++)
	{
		g.M(GX+i*ST,GY);
		g.L(GX+i*ST,GY+(BN-1)*ST);
		g.M(GX,GY+i*ST);
		g.L(GX+(BN-1)*ST,GY+i*ST);
	}
	g.fin();
	g.rgba32(0xff4a3418);
	Stroke(0.9,1.8);
	// the star points
	for(int i=0;i<5;i++)
	{
		int r=3;
		int c=3;
		if(i==1)c=11;
		if(i==2)r=11;
		if(i==3)
		{
			r=11;
			c=11;
		}
		if(i==4)
		{
			r=7;
			c=7;
		}
		Circle(GX+c*ST,GY+r*ST,0,3.2,1,0xff4a3418);
	}
	char b2[4];
	for(int i=0;i<BN;i++)
	{
		b2[0]='a'+i;
		b2[1]=0;
		TextC(b2,GX+i*ST,BY+14,1.3,0xff6a4a22,1.0);
		TextC(b2,GX+i*ST,BY+BS-14,1.3,0xff6a4a22,1.0);
		snprintf(b2,4,"%d",BN-i);
		TextC(b2,BX+14,GY+i*ST,1.3,0xff6a4a22,1.0);
		TextC(b2,BX+BS-14,GY+i*ST,1.3,0xff6a4a22,1.0);
	}

	for(int p=0;p<NN;p++)
	{
		if(b[p]!=0)Stone(PtX(p),PtY(p),b[p],255);
	}
	// the last move
	if(hN>0)
	{
		int p=hMove[hN-1];
		int c=0xffe03020;
		Circle(PtX(p),PtY(p),0,3.5,1.2,c);
	}
	// the winning line
	if(gameOver==1&&winA>=0)
	{
		g.clear();
		g.M(PtX(winA),PtY(winA));
		g.L(PtX(winB),PtY(winB));
		g.fin();
		g.rgba32(0xc0e03020);
		Stroke(3.5,2.);
	}
	// where a click would put a stone
	if(HumanTurn()!=0)
	{
		int hp=PtAt(mx,my);
		if(hp>=0)
		{
			if(b[hp]==0)Stone(PtX(hp),PtY(hp),side,110);
		}
	}
}

// ---------------------------------------------------------------- panel

#define B_NEW 0
#define B_UNDO 1
#define B_BLACK 2
#define B_WHITE 3
#define B_LEVEL 4
#define B_RULE 5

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
	if(exact!=0)return "Rule: Exactly five";
	return "Rule: Freestyle";
}

void Status(char* s, char* s2)
{
	s2[0]=0;
	if(setup!=0)
	{
		snprintf(s,64,"Set up, then Start");
		if(exact!=0)snprintf(s2,64,"six in a row don't win");
		else snprintf(s2,64,"five or more in a row win");
		return;
	}
	if(gameOver==1)
	{
		if(winner>0)snprintf(s,64,"Black wins");
		else snprintf(s,64,"White wins");
		snprintf(s2,64,"five in a row");
		return;
	}
	if(gameOver==2)
	{
		snprintf(s,64,"Draw");
		snprintf(s2,64,"the board is full");
		return;
	}
	if(thinking!=0)snprintf(s,64,"Computer thinks...");
	else if(side>0)snprintf(s,64,"Black to move");
	else snprintf(s,64,"White to move");
	if(overline!=0)snprintf(s2,64,"six in a row: no win");
}

void DrawPanel(int mx, int my)
{
	Text("GOMOKU",PX,BY+38,3.2,0xfff0d8a8,2.2);
	char s[64];
	char s2[64];
	Status(s,s2);
	int sc=0xffd8c8b0;
	if(gameOver!=0)sc=0xffffd040;
	Text(s,PX,BY+76,1.8,sc,1.3);
	Text(s2,PX,BY+98,1.5,0xffb8a890,1.1);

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
		if(i==B_UNDO&&(hN==0||setup!=0))tc=0xff806a58;
		Text(BtnText(i),PX+10,y+BTN_H/2+6,1.7,tc,1.2);
	}

	// the moves so far: Black's and White's, a row per pair; the last fit
	int rows=(hN+1)/2;
	int maxL=11;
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
			PtName(hMove[q],b2);
			int col=0xffe8d8c0;
			if(q==hN-1)col=0xffffd040;
			Text(b2,PX+44+h*70,y,1.4,col,1.0);
		}
	}
}

// ---------------------------------------------------------------- input

void Apply(int i)
{
	if(i==B_BLACK)player[0]=1-player[0];
	if(i==B_WHITE)player[1]=1-player[1];
	if(i==B_LEVEL)level=(level+1)%3;
	if(i==B_RULE)exact=1-exact;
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
}

void Answer(int yes)
{
	int i=dlgFor;
	dlg=0;
	if(yes==0)return;
	if(i!=B_NEW)Apply(i);
	EnterSetup();
}

#define DLG_X 116
#define DLG_Y 225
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

void Draw(int mx, int my)
{
	g.rgba32(0xff241a12);
	g.FillRT();
	DrawBoard(mx,my);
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

	InitGomoku();
	player[0]=0;
	player[1]=1;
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
		if(setup==0&&dlg==0&&gameOver==0&&PlayerOf(side)!=0)
		{
			if(thinking==0)
			{
				thinking=1;
				dirty=1;
			}
			else
			{
				int p=Think();
				thinking=0;
				if(p<0)gameOver=2;
				else DoMove(p);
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
				else if(HumanTurn()!=0)
				{
					int p=PtAt(mx,my);
					if(p>=0)DoMove(p);
				}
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

		if(dirty!=0)
		{
			Draw(mx,my);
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
