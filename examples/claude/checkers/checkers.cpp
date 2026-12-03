// Checkers (draughts) on an 8x8 board, with Eastern European or English
// rules, against the computer or for two players.
//
//   Scinc checkers.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// Eastern European rules: White moves first. Men move forward one square and
// capture forwards and backwards. Kings fly: they move any distance along a diagonal
// and capture a piece at any distance, landing on any free square behind it.
// A man that reaches the last row during a capture becomes a king at once and
// goes on capturing as a king.
// English rules: Black moves first. Men move and capture forwards only; kings
// move and capture one square in any direction. A man that reaches the last
// row ends its move there, even in the middle of a capture.
// Both: capturing is compulsory, but any capture may be chosen, not only the
// longest; a capture must be followed to its end; captured pieces leave the
// board after the move, so none can be jumped twice. The side that cannot
// move loses. Draw: the same position for the third time, or 25 moves by each
// side with no capture and no man moved.
// Giveaway (a button, with either rules): the same moves, and capturing is
// still compulsory, but the side that cannot move, because it has no pieces
// left or is blocked, wins. The game is to make the other side take yours.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing) and pauses
// the game meanwhile; ending it goes back to setup.
//
// Mouse: click a piece, then the square to go to. When several captures end
// on the same square, click the squares along the way one by one. Right
// click or Esc drops the selection. Keys: N new game, U or Backspace undo,
// F flip the board.
//
// The computer searches with alpha-beta (negamax): captures are always
// followed to the end, and Hard deepens the search for as long as its time
// allows. Easy adds noise to its choice. Giveaway has an evaluation of its
// own: pieces count against their side, and so do the moves it still has.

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

#include "checkers.h"

// ---------------------------------------------------------------- game

#define MAXH 600
#define TXTL 40
int hBd[38400];      // MAXH*64: the board before each move
int hSide[MAXH];
int hQuiet[MAXH];
int hFrom[MAXH];
int hTo[MAXH];
char hTxt[24000];    // MAXH*TXTL: each move written down
int hN=0;

int quiet=0;         // plies with no capture and no man moved
int gameOver=0;      // 0 playing, 1 won (winner), 2 drawn
int winner=0;
int drawRep=0;       // the draw came from repetition (else the 25 moves)
int lastFrom=-1;
int lastTo=-1;

int player[2];       // [0] White, [1] Black: 0 human, 1 computer
int flip=0;

int PlayerOf(int s)
{
	if(s>0)return player[0];
	return player[1];
}

void SetupBoard()
{
	for(int i=0;i<64;i++)bd[i]=0;
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			if(((r+c)&1)==0)continue;
			if(r<3)bd[r*8+c]=-1;
			if(r>4)bd[r*8+c]=1;
		}
	}
}

// the UI's selection: the squares clicked so far along a move's path
int selPath[MAXP];
int selN=0;

// a move being shown, before it goes onto the board
int animOn=0;
float animT0=0;
float animHop=0.15;
int aPath[MAXP];
int aPathN=0;
int aCaps[MAXC];
int aCapP[MAXC];
int aCapN=0;
int aOrig=0;
int aFinal=0;

int thinking=0;      // 1: the "thinking" frame is shown, search next

// Setup: before a game starts, the settings can be changed freely and the
// board waits; the game starts with the Start game button. During a game,
// changing a setting (or New game) first asks, in a dialog that pauses the
// game; agreeing ends the game and goes back to setup.
int setup=1;
int dlg=0;           // the dialog is open
int dlgFor=-1;       // the button that opened it

void CheckEnd()
{
	int n=GenMoves(side,UIPLY);
	if(n==0)
	{
		gameOver=1;
		winner=-side;
		if(giveaway!=0)winner=side;   // out of pieces or blocked: a win
		return;
	}
	if(quiet>=50)
	{
		gameOver=2;
		drawRep=0;
		return;
	}
	int same=0;
	for(int j=0;j<hN;j++)
	{
		if(hSide[j]!=side)continue;
		int eq=1;
		for(int i=0;i<64;i++)
		{
			if(hBd[j*64+i]!=bd[i])
			{
				eq=0;
				break;
			}
		}
		if(eq!=0)same++;
	}
	if(same>=2)
	{
		gameOver=2;
		drawRep=1;
	}
}

void NewGame()
{
	SetupBoard();
	side=1;
	if(rules==EN)side=-1;
	hN=0;
	quiet=0;
	gameOver=0;
	winner=0;
	lastFrom=-1;
	lastTo=-1;
	selN=0;
	animOn=0;
	thinking=0;
	CheckEnd();
}

// square names: Eastern European a1..h8, English 1..32
int PutSq(char* b, int at, int sq)
{
	int r=sq>>3;
	int c=sq&7;
	if(rules==EE)
	{
		b[at]='a'+c;
		b[at+1]='1'+7-r;
		return at+2;
	}
	int num=r*4+c/2+1;
	if(num>=10)
	{
		b[at]='0'+num/10;
		at++;
	}
	b[at]='0'+num%10;
	return at+1;
}

void WriteMove(char* b)
{
	int at=0;
	at=PutSq(b,at,aPath[0]);
	int sep='-';
	if(aCapN>0)
	{
		sep=':';
		if(rules==EN)sep='x';
	}
	for(int i=1;i<aPathN;i++)
	{
		if(at>TXTL-5)break;
		b[at]=sep;
		at=PutSq(b,at+1,aPath[i]);
	}
	b[at]=0;
}

// Shows move k of list ply, then puts it on the board (Finish).
void StartMove(int k, float hop)
{
	aPathN=mPathN[k];
	for(int i=0;i<aPathN;i++)aPath[i]=mPath[k*MAXP+i];
	aCapN=mCapN[k];
	for(int i=0;i<aCapN;i++)
	{
		aCaps[i]=mCaps[k*MAXC+i];
		aCapP[i]=mCapP[k*MAXC+i];
	}
	aOrig=mOrig[k];
	aFinal=mFinal[k];
	animHop=hop;
	animT0=Time();
	animOn=1;
	selN=0;
}

void Finish()
{
	animOn=0;
	if(hN<MAXH)
	{
		for(int i=0;i<64;i++)hBd[hN*64+i]=bd[i];
		hSide[hN]=side;
		hQuiet[hN]=quiet;
		hFrom[hN]=lastFrom;
		hTo[hN]=lastTo;
		char line[TXTL];
		WriteMove(line);
		for(int i=0;i<TXTL;i++)
		{
			hTxt[hN*TXTL+i]=line[i];
			if(line[i]==0)break;
		}
		hN++;
	}
	bd[aPath[0]]=0;
	for(int i=0;i<aCapN;i++)bd[aCaps[i]]=0;
	bd[aPath[aPathN-1]]=aFinal;
	if(aCapN>0||IsKing(aOrig)==0)quiet=0;
	else quiet++;
	lastFrom=aPath[0];
	lastTo=aPath[aPathN-1];
	side=-side;
	CheckEnd();
}

void UndoOne()
{
	if(hN==0)return;
	hN--;
	for(int i=0;i<64;i++)bd[i]=hBd[hN*64+i];
	side=hSide[hN];
	quiet=hQuiet[hN];
	lastFrom=hFrom[hN];
	lastTo=hTo[hN];
}

// Takes back the last move of a human, and the computer's replies after it.
void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(animOn!=0)return;
	if(hN==0)return;
	UndoOne();
	while(hN>0&&PlayerOf(side)!=0)UndoOne();
	gameOver=0;
	selN=0;
	thinking=0;
	CheckEnd();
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
#define NBTN 8
#define LIST_Y 434

float SqX(int sq)
{
	int c=sq&7;
	if(flip!=0)c=7-c;
	return BX+c*SQ+SQ/2;
}
float SqY(int sq)
{
	int r=sq>>3;
	if(flip!=0)r=7-r;
	return BY+r*SQ+SQ/2;
}
int SqAt(int x, int y)
{
	if(x<BX)return -1;
	if(y<BY)return -1;
	int c=(x-BX)/SQ;
	int r=(y-BY)/SQ;
	if(c>7)return -1;
	if(r>7)return -1;
	if(flip!=0)
	{
		c=7-c;
		r=7-r;
	}
	return r*8+c;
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

void Crown(float x, float y, int fillc, int linec)
{
	g.clear();
	g.M(x-11,y+7);
	g.L(x+11,y+7);
	g.L(x+12,y-5);
	g.L(x+6,y+1);
	g.L(x,y-9);
	g.L(x-6,y+1);
	g.L(x-12,y-5);
	g.close();
	g.fin();
	g.rgba32(fillc);
	g.fill1();
	g.rgba32(linec);
	Stroke(1.,2.);
	Circle(x,y-10,0,1.8,1,fillc);
	Circle(x-12,y-6,0,1.6,1,fillc);
	Circle(x+12,y-6,0,1.6,1,fillc);
}

// a piece; a is its opacity 0..255
void Piece(float x, float y, int p, int a)
{
	int al=a<<24;
	int sh=((a*96/255)<<24);
	Circle(x+2,y+4,0,24,4,sh);
	if(p>0)
	{
		Circle(x,y,0,25,1.2,al|0xeee3cc);
		Circle(x,y,25,0.8,1,al|0xa8977a);
		Circle(x,y,18,0.6,1.2,al|0xc8b896);
		Circle(x,y,11,0.5,1.2,al|0xd6c8aa);
		Circle(x-7,y-9,0,5,9,((a*90/255)<<24)|0xffffff);
	}
	else
	{
		Circle(x,y,0,25,1.2,al|0x2e2826);
		Circle(x,y,25,0.8,1,al|0x0e0b0a);
		Circle(x,y,18,0.6,1.2,al|0x4a403c);
		Circle(x,y,11,0.5,1.2,al|0x3e3532);
		Circle(x-7,y-9,0,5,9,((a*40/255)<<24)|0xffffff);
	}
	if(IsKing(p)!=0)
	{
		if(p>0)Crown(x,y+1,al|0xd9a72e,al|0x7a5410);
		else Crown(x,y+1,al|0xe8b83a,al|0x1a1206);
	}
}

// Is sq the start of a UI move / the next square of one matching the
// selection / the end of one?
int Movable(int sq)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		if(mFrom[UIPLY*MAXM+i]==sq)return 1;
	}
	return 0;
}

int Matches(int k)
{
	if(mPathN[k]<selN)return 0;
	for(int j=0;j<selN;j++)
	{
		if(mPath[k*MAXP+j]!=selPath[j])return 0;
	}
	return 1;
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

void DrawBoard(float T)
{
	// frame and coordinates
	Rect(BX-22,BY-22,8*SQ+44,8*SQ+44,0xff4a2f1a);
	Rect(BX-3,BY-3,8*SQ+6,8*SQ+6,0xff2a1a0e);
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			int col=0xffead6ae;
			if(((r+c)&1)!=0)col=0xff8b5a35;
			Rect(BX+c*SQ,BY+r*SQ,SQ,SQ,col);
		}
	}
	char b[4];
	for(int i=0;i<8;i++)
	{
		int c=i;
		int r=i;
		if(flip!=0)
		{
			c=7-i;
			r=7-i;
		}
		if(rules==EE)
		{
			b[0]='a'+c;
			b[1]=0;
			TextC(b,BX+i*SQ+SQ/2,BY+8*SQ+11,1.5,0xffd8c0a0,1.1);
			TextC(b,BX+i*SQ+SQ/2,BY-11,1.5,0xffd8c0a0,1.1);
			b[0]='1'+7-r;
			TextC(b,BX-11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
			TextC(b,BX+8*SQ+11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
		}
	}
	if(rules==EN)
	{
		// the numbers of the dark squares, in their corners
		for(int sq=0;sq<64;sq++)
		{
			if((((sq>>3)+(sq&7))&1)==0)continue;
			int at=PutSq(b,0,sq);
			b[at]=0;
			Text(b,SqX(sq)-SQ/2+4,SqY(sq)-SQ/2+12,1.2,0xa0f0dcc0,0.9);
		}
	}

	// the last move
	if(lastFrom>=0&&animOn==0)
	{
		Rect(SqX(lastFrom)-SQ/2,SqY(lastFrom)-SQ/2,SQ,SQ,0x50f0c040);
		Rect(SqX(lastTo)-SQ/2,SqY(lastTo)-SQ/2,SQ,SQ,0x60f0c040);
	}
}

void DrawPieces(float T)
{
	// a move being shown: where along its path is the piece?
	int hop=0;
	float f=0;
	if(animOn!=0)
	{
		float u=(T-animT0)/animHop;
		hop=int(u);
		f=u-hop;
		if(hop>=aPathN-1)
		{
			hop=aPathN-2;
			f=1;
		}
		f=f*f*(3-2*f);
	}
	for(int sq=0;sq<64;sq++)
	{
		int p=bd[sq];
		if(p==0)continue;
		int a=255;
		if(animOn!=0)
		{
			if(sq==aPath[0])continue;
			for(int i=0;i<aCapN;i++)
			{
				if(aCaps[i]!=sq)continue;
				// captured on hop i: it fades once the piece is past
				if(hop>i)a=0;
				else if(hop==i)a=int(255*(1-f));
			}
			if(a<=0)continue;
		}
		Piece(SqX(sq),SqY(sq),p,a);
	}

	if(HumanTurn()!=0)
	{
		// what can be clicked: the pieces that can move, or, once one is
		// picked, the squares along its moves
		int n=mvN[UIPLY];
		if(selN==0)
		{
			for(int sq=0;sq<64;sq++)
			{
				if(Movable(sq)!=0)Circle(SqX(sq),SqY(sq),28,1.2,1.2,0xc060e070);
			}
		}
		else
		{
			int s0=selPath[0];
			Circle(SqX(s0),SqY(s0),28,2,1.2,0xffffd040);
			// pieces taken so far along the clicked path
			for(int i=0;i<n;i++)
			{
				int k=UIPLY*MAXM+i;
				if(Matches(k)==0)continue;
				for(int j=0;j<selN-1;j++)
				{
					int cs=mCaps[k*MAXC+j];
					Circle(SqX(cs),SqY(cs),22,2,1.2,0xe0e04030);
				}
				int nx=mPath[k*MAXP+selN];
				Circle(SqX(nx),SqY(nx),0,7,1.5,0xd050e070);
				int last=mPath[k*MAXP+mPathN[k]-1];
				Circle(SqX(last),SqY(last),20,1.5,1.2,0xa050e070);
			}
			for(int j=1;j<selN;j++)
			{
				int s=selPath[j];
				Circle(SqX(s),SqY(s),0,9,1.5,0xffffd040);
			}
		}
	}

	if(animOn!=0)
	{
		int s0=aPath[hop];
		int s1=aPath[hop+1];
		float x=SqX(s0)+(SqX(s1)-SqX(s0))*f;
		float y=SqY(s0)+(SqY(s1)-SqY(s0))*f;
		// a lifted piece: bigger shadow
		Circle(x+5,y+8,0,22,8,0x40000000);
		int p=aOrig;
		if(hop==aPathN-2&&f>=1)p=aFinal;
		Piece(x,y-2,p,255);
	}
}

// the buttons, top to bottom
#define B_NEW 0
#define B_UNDO 1
#define B_RULES 2
#define B_GIVE 3
#define B_WHITE 4
#define B_BLACK 5
#define B_LEVEL 6
#define B_FLIP 7

char* BtnText(int i)
{
	if(i==B_NEW)
	{
		if(setup!=0)return "Start game";
		return "New game";
	}
	if(i==B_UNDO)return "Undo";
	if(i==B_RULES)
	{
		if(rules==EE)return "Rules: Eastern Europe";
		return "Rules: English";
	}
	if(i==B_GIVE)
	{
		if(giveaway!=0)return "Giveaway: On";
		return "Giveaway: Off";
	}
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
	return "Flip board";
}

void Status(char* b)
{
	if(setup!=0)
	{
		snprintf(b,64,"Set up, then Start");
		return;
	}
	if(gameOver==1)
	{
		if(winner>0)snprintf(b,64,"White wins");
		else snprintf(b,64,"Black wins");
		return;
	}
	if(gameOver==2)
	{
		if(drawRep!=0)snprintf(b,64,"Draw: repetition");
		else snprintf(b,64,"Draw: 25 moves");
		return;
	}
	if(thinking!=0)
	{
		snprintf(b,64,"Computer thinks...");
		return;
	}
	if(side>0)snprintf(b,64,"White to move");
	else snprintf(b,64,"Black to move");
}

void HistText(int j, char* line)
{
	for(int i=0;i<TXTL;i++)
	{
		line[i]=hTxt[j*TXTL+i];
		if(line[i]==0)break;
	}
}

int HistLen(int j)
{
	int n=0;
	while(n<TXTL&&hTxt[j*TXTL+n]!=0)n++;
	return n;
}

void DrawPanel(int mx, int my)
{
	if(giveaway!=0)Text("GIVEAWAY",PX,BY+24,3.2,0xfff0d8a8,2.2);
	else Text("CHECKERS",PX,BY+24,3.2,0xfff0d8a8,2.2);
	char b[64];
	Status(b);
	int sc=0xffd8c8b0;
	if(gameOver!=0)sc=0xffffd040;
	Text(b,PX,BY+62,1.8,sc,1.3);
	if(setup==0&&gameOver==0&&thinking==0&&mvCap[UIPLY]!=0)Text("must capture",PX,BY+62+22,1.5,0xffe08060,1.1);

	int hb=BtnAt(mx,my);
	for(int i=0;i<NBTN;i++)
	{
		float y=BTN_Y+i*BTN_S;
		int bg=0xff3a281a;
		if(i==hb&&dlg==0)bg=0xff5a3e26;
		if(i==B_NEW&&setup!=0)
		{
			bg=0xff2e5a2a;            // Start game stands out
			if(i==hb&&dlg==0)bg=0xff3e7a38;
		}
		Rect(PX,y,PW,BTN_H,bg);
		Frame(PX,y,PW,BTN_H,0xff7a5a3a,0.8);
		int tc=0xffe8d8c0;
		if(i==B_UNDO&&(hN==0||animOn!=0||setup!=0))tc=0xff806a58;
		// a long label is written smaller, to fit the button
		float ts=1.7;
		int len=TextLen(BtnText(i));
		if(len>17)ts=29.0/len;
		Text(BtnText(i),PX+10,y+BTN_H/2+6,ts,tc,1.2);
	}

	// the moves so far: a row per move pair; when either move is a long
	// capture, the pair takes two rows and a long move the width of both
	// columns. The last rows fit.
	// row kinds: 0 a pair, 1 one move written wide, 2 the first move alone,
	// 3 the second move alone (in its column)
	int rowPly[MAXH];
	int rowK[MAXH];
	int rows=0;
	for(int j=0;j<hN;j+=2)
	{
		if(rows>=MAXH-2)break;
		int aL=0;
		if(HistLen(j)>10)aL=1;
		int bE=0;
		if(j+1<hN)bE=1;
		int bL=0;
		if(bE!=0&&HistLen(j+1)>10)bL=1;
		rowPly[rows]=j;
		if(aL==0&&bL==0)
		{
			rowK[rows]=0;
			rows++;
			continue;
		}
		rowK[rows]=2;
		if(aL!=0)rowK[rows]=1;
		rows++;
		if(bE!=0)
		{
			rowPly[rows]=j+1;
			rowK[rows]=3;
			if(bL!=0)rowK[rows]=1;
			rows++;
		}
	}
	int maxL=8;
	int l0=0;
	if(rows>maxL)l0=rows-maxL;
	char line[TXTL];
	for(int l=l0;l<rows;l++)
	{
		float y=LIST_Y+(l-l0)*19;
		int p=rowPly[l];
		int k=rowK[l];
		if((p&1)==0)
		{
			snprintf(b,64,"%d.",p/2+1);
			Text(b,PX,y,1.4,0xff9a8670,1.0);
		}
		for(int h=0;h<2;h++)
		{
			int q=p+h;
			if(q>=hN)break;
			if(h==1&&k!=0)break;
			HistText(q,line);
			int col=0xffe8d8c0;
			if(q==hN-1)col=0xffffd040;
			float x=PX+34;
			if(k==3||h==1)x=PX+34+86;
			float ts=1.4;
			int len=TextLen(line);
			if(len>20)ts=28.0/len;
			Text(line,x,y,ts,col,1.0);
		}
	}
}


// ---------------------------------------------------------------- input

void OnSquare(int sq)
{
	if(HumanTurn()==0)return;
	if(sq<0)
	{
		selN=0;
		return;
	}
	int n=mvN[UIPLY];
	if(selN<=1&&Movable(sq)!=0)
	{
		if(selN==1&&selPath[0]==sq)selN=0;   // click again: drop it
		else
		{
			selPath[0]=sq;
			selN=1;
		}
		return;
	}
	if(selN==0)return;
	// the next square of a move, or the end of exactly one move
	int next=0;
	int endK=-1;
	int ends=0;
	for(int i=0;i<n;i++)
	{
		int k=UIPLY*MAXM+i;
		if(Matches(k)==0)continue;
		if(mPath[k*MAXP+selN]==sq)next=1;
		if(mPath[k*MAXP+mPathN[k]-1]==sq)
		{
			ends++;
			endK=k;
		}
	}
	if(next!=0)
	{
		selPath[selN]=sq;
		selN++;
		// a move that ends here is complete (it can't be continued)
		for(int i=0;i<n;i++)
		{
			int k=UIPLY*MAXM+i;
			if(Matches(k)==0)continue;
			if(mPathN[k]==selN)
			{
				StartMove(k,0.09);
				return;
			}
		}
		return;
	}
	if(ends==1)
	{
		StartMove(endK,0.09);
		return;
	}
	if(selN==1)selN=0;
}

// changes a game setting
void Apply(int i)
{
	if(i==B_RULES)rules=1-rules;
	if(i==B_GIVE)giveaway=1-giveaway;
	if(i==B_WHITE)player[0]=1-player[0];
	if(i==B_BLACK)player[1]=1-player[1];
	if(i==B_LEVEL)level=(level+1)%3;
	if(i==B_WHITE||i==B_BLACK)
	{
		// facing the human who plays alone against the computer
		if(player[0]==1&&player[1]==0)flip=1;
		if(player[0]==0&&player[1]==1)flip=0;
	}
}

// back to setup: the start position of the rules now chosen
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
	if(i==B_FLIP)
	{
		flip=1-flip;
		return;
	}
	if(setup!=0)
	{
		if(i==B_NEW)
		{
			NewGame();     // the rules may have changed
			setup=0;
			return;
		}
		Apply(i);
		NewGame();
		return;
	}
	if(gameOver!=0)
	{
		// the game is over: nothing to lose
		if(i!=B_NEW)Apply(i);
		EnterSetup();
		return;
	}
	dlg=1;
	dlgFor=i;
	selN=0;
}

// the dialog's answer
void Answer(int yes)
{
	int i=dlgFor;
	dlg=0;
	if(yes==0)return;
	if(i!=B_NEW)Apply(i);
	EnterSetup();
}

// the dialog: a box over the board with a question and two buttons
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
	if(x>=x0&&x<x0+DLG_BW)return 1;            // yes
	if(x>=x0+DLG_BW+20&&x<x0+DLG_BW*2+20)return 0;   // no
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
	DrawBoard(T);
	DrawPieces(T);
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

	InitRules();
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
			if(T-animT0>=animHop*(aPathN-1)+0.05)
			{
				Finish();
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
				int i=Think();
				thinking=0;
				StartMove(i,0.2);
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
			if(key=='f')flip=1-flip;
			if(key==1000)selN=0;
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
				int b=BtnAt(mx,my);
				if(b>=0)OnButton(b);
				else OnSquare(SqAt(mx,my));
			}
			dirty=1;
		}
		if((mb&4)!=0&&(prevMB&4)==0)
		{
			selN=0;
			dirty=1;
		}
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)
		{
			if(BtnAt(mx,my)!=BtnAt(prevMX,prevMY))dirty=1;
			if(dlg!=0&&DlgAt(mx,my)!=DlgAt(prevMX,prevMY))dirty=1;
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
