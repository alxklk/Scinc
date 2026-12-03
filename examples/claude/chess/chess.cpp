// Chess against the computer, or for two players.
//
//   Scinc chess.cpp [-x2]      (-x2: a window twice as big, for HiDPI)
//
// All the rules: castling, en passant, promotion (a choice of four pieces),
// check, checkmate and stalemate; draws by the same position three times,
// 50 moves by each side with no capture and no pawn moved, and too little
// material left to mate. Moves are written in algebraic notation.
//
// A game starts with the Start game button (or Enter); before that the
// settings change freely. Changing a setting during a game, or New game,
// asks first (Enter or Y: end the game, Esc or N: keep playing) and pauses
// the game meanwhile; ending it goes back to setup.
//
// Mouse: click a piece, then the square to go to, or drag the piece there.
// Right click or Esc drops the selection. Keys: N new game, U or Backspace
// undo, F flip the board.
//
// The computer searches with alpha-beta (negamax) and a transposition
// table, follows captures to the end, answers checks at full depth and tries
// passing (null move) to cut off hopeless lines. Easy looks 2 moves ahead and
// adds noise to its choice, Medium 4, Hard as deep as 3 seconds allow.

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

#include "chess.h"

// ---------------------------------------------------------------- game

// the moves of the game are the engine's stack (sp); their names:
#define MAXH 1000
#define TXTL 12
char hTxt[12000];    // MAXH*TXTL
int hN=0;

// 0 playing, 1 checkmate (winner), 2 stalemate, 3 the 50 moves,
// 4 repetition, 5 no mating material
int gameOver=0;
int winner=0;
int lastFrom=-1;
int lastTo=-1;

int player[2];       // [0] White, [1] Black: 0 human, 1 computer
int flip=0;

int PlayerOf(int s)
{
	if(s>0)return player[0];
	return player[1];
}

// the UI's selection: a piece picked up, maybe being dragged
int selSq=-1;
int dragOn=0;        // the button is held since the piece was picked
int dragMoved=0;     // and the mouse has moved: the piece follows it
int pressX=0;
int pressY=0;

// a promotion waiting for the choice of piece
int promoOn=0;
int promoFrom=0;
int promoTo=0;
int promoDur=0;

// a move being shown, before it goes onto the board
int animOn=0;
float animT0=0;
float animDur=0.2;
int aMove=0;

int thinking=0;      // 1: the "thinking" frame is shown, search next

// setup and the confirmation dialog, as in claude/checkers
int setup=1;
int dlg=0;
int dlgFor=-1;

void CheckEnd()
{
	gameOver=0;
	int n=GenLegal(UIPLY);
	if(n==0)
	{
		if(InCheck(side)!=0)
		{
			gameOver=1;
			winner=-side;
		}
		else gameOver=2;
		return;
	}
	if(half>=100)
	{
		gameOver=3;
		return;
	}
	if(RepCount()>=2)
	{
		gameOver=4;
		return;
	}
	if(Insufficient()!=0)gameOver=5;
}

void LastMove()
{
	lastFrom=-1;
	lastTo=-1;
	if(sp>0)
	{
		lastFrom=From(uMove[sp-1]);
		lastTo=To(uMove[sp-1]);
	}
}

void NewGame()
{
	SetFen(START);
	ClearTT();
	hN=0;
	gameOver=0;
	winner=0;
	LastMove();
	selSq=-1;
	dragOn=0;
	promoOn=0;
	animOn=0;
	thinking=0;
	CheckEnd();
}

// puts move m on the board, with its name in the list
void DoMove(int m)
{
	animOn=0;
	if(hN<MAXH&&sp<MAXSTK-MAXPLY-2)
	{
		char t[TXTL];
		San(m,t);
		for(int i=0;i<TXTL;i++)
		{
			hTxt[hN*TXTL+i]=t[i];
			if(t[i]==0)break;
		}
		Make(m);
		hN++;
	}
	LastMove();
	selSq=-1;
	CheckEnd();
}

// shows move m for dur seconds, then puts it on the board
void StartMove(int m, float dur)
{
	selSq=-1;
	dragOn=0;
	promoOn=0;
	if(dur<=0)
	{
		DoMove(m);
		return;
	}
	aMove=m;
	animDur=dur;
	animT0=Time();
	animOn=1;
}

void Undo()
{
	if(setup!=0)return;
	if(dlg!=0)return;
	if(animOn!=0)return;
	if(hN==0)return;
	Unmake();
	hN--;
	// back to a human's turn, unless the computer plays both sides
	if(player[0]+player[1]<2)
	{
		while(hN>0&&PlayerOf(side)!=0)
		{
			Unmake();
			hN--;
		}
	}
	gameOver=0;
	selSq=-1;
	promoOn=0;
	thinking=0;
	LastMove();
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
#define NBTN 6
#define CAP_Y 366
#define LIST_Y 434

// screen position of a square's centre (0x88 squares)
float SqX(int sq)
{
	int c=sq&7;
	if(flip!=0)c=7-c;
	return BX+c*SQ+SQ/2;
}
float SqY(int sq)
{
	int r=sq>>4;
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
	return r*16+c;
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

// ---------------------------------------------------------------- pieces

// The pieces are drawn from parts, back to front, in a 64-unit box around
// (pcx, pcy) scaled by pk: each part is filled and outlined.
float pcx=0;
float pcy=0;
float pk=1;
int pFill=0;
int pLine=0;
int pDet=0;
float pLW=1;

void PM(float x, float y)
{
	g.M(pcx+x*pk,pcy+y*pk);
}
void PL(float x, float y)
{
	g.L(pcx+x*pk,pcy+y*pk);
}
void PQ(float x1, float y1, float x, float y)
{
	g.Q(pcx+x1*pk,pcy+y1*pk,pcx+x*pk,pcy+y*pk);
}
void PEnd()
{
	g.close();
	g.fin();
	g.rgba32(pFill);
	g.fill1();
	g.rgba32(pLine);
	Stroke(pLW,2.);
}
void PBall(float x, float y, float r)
{
	Circle(pcx+x*pk,pcy+y*pk,0,r*pk,0.8,pFill);
	Circle(pcx+x*pk,pcy+y*pk,r*pk,pLW*0.55,0.8,pLine);
}
// a detail line inside a part
void PLine(float x1, float y1, float x2, float y2)
{
	g.clear();
	PM(x1,y1);
	PL(x2,y2);
	g.fin();
	g.rgba32(pDet);
	Stroke(pLW*0.8,2.);
}
void PRect(float x0, float y0, float x1, float y1)
{
	g.clear();
	PM(x0,y0);
	PL(x1,y0);
	PL(x1,y1);
	PL(x0,y1);
	PEnd();
}

void PBase()
{
	g.clear();
	PM(-19,27);
	PL(19,27);
	PQ(19,19,13,19);
	PL(-13,19);
	PQ(-19,19,-19,27);
	PEnd();
}

// the body of the queen and the king
void PTallBody()
{
	g.clear();
	PM(-12,20);
	PQ(-6,6,-6,-4);
	PL(6,-4);
	PQ(6,6,12,20);
	PEnd();
}

// piece p at (x, y), size: the square it fills, a: opacity 0..255
void DrawPiece(float x, float y, int p, float size, int a)
{
	int t=Abs(p);
	pcx=x;
	pcy=y;
	pk=size/62;
	pLW=0.5+0.8*pk;
	int al=a<<24;
	if(p>0)
	{
		pFill=al|0xf6f0e2;
		pLine=al|0x221a12;
		pDet=al|0x221a12;
	}
	else
	{
		pFill=al|0x2c2824;
		pLine=al|0x060504;
		pDet=al|0xc8beac;
	}
	if(t==PAWN)
	{
		g.clear();
		PM(-13,20);
		PQ(-11,6,-5,2);
		PL(5,2);
		PQ(11,6,13,20);
		PEnd();
		g.clear();
		PM(-9,4);
		PQ(-9,-2,-4,-2);
		PL(4,-2);
		PQ(9,-2,9,4);
		PEnd();
		PBall(0,-10,9);
	}
	else if(t==ROOK)
	{
		g.clear();
		PM(-12,20);
		PL(-10,-6);
		PL(10,-6);
		PL(12,20);
		PEnd();
		g.clear();
		PM(-15,-5);
		PL(15,-5);
		PL(15,-24);
		PL(9,-24);
		PL(9,-18);
		PL(3,-18);
		PL(3,-24);
		PL(-3,-24);
		PL(-3,-18);
		PL(-9,-18);
		PL(-9,-24);
		PL(-15,-24);
		PEnd();
		PLine(-11,-11,11,-11);
	}
	else if(t==BISHOP)
	{
		g.clear();
		PM(-11,20);
		PQ(-6,8,-5,0);
		PL(5,0);
		PQ(6,8,11,20);
		PEnd();
		PBall(0,-29,3.5);
		g.clear();
		PM(0,-27);
		PQ(13,-17,8,-3);
		PL(-8,-3);
		PQ(-13,-17,0,-27);
		PEnd();
		PRect(-10,2,10,-3);
		PLine(4,-20,-1,-12);
	}
	else if(t==KNIGHT)
	{
		g.clear();
		PM(13,21);
		PQ(17,-2,7,-18);
		PL(5,-27);
		PL(0,-21);
		PQ(-6,-21,-10,-15);
		PL(-18,-4);
		PQ(-20,1,-15,3);
		PL(-12,2);
		PQ(-8,0,-4,-2);
		PQ(-1,2,-6,8);
		PQ(-11,14,-12,21);
		PEnd();
		Circle(pcx-6*pk,pcy-12*pk,0,1.9*pk,0.8,pDet);
		Circle(pcx-15.5*pk,pcy-2*pk,0,1.1*pk,0.8,pDet);
		g.clear();
		PM(8,-15);
		PQ(14,-2,11,14);
		g.fin();
		g.rgba32(pDet);
		Stroke(pLW*0.8,2.);
	}
	else if(t==QUEEN)
	{
		PTallBody();
		g.clear();
		PM(-9,-3);
		PL(-15,-20);
		PL(-6,-11);
		PL(0,-23);
		PL(6,-11);
		PL(15,-20);
		PL(9,-3);
		PEnd();
		PBall(-15,-21,3);
		PBall(0,-25,3);
		PBall(15,-21,3);
		PRect(-10,-1,10,-6);
	}
	else
	{
		PTallBody();
		g.clear();
		PM(-2,-31);
		PL(2,-31);
		PL(2,-27);
		PL(6,-27);
		PL(6,-23);
		PL(2,-23);
		PL(2,-16);
		PL(-2,-16);
		PL(-2,-23);
		PL(-6,-23);
		PL(-6,-27);
		PL(-2,-27);
		PEnd();
		g.clear();
		PM(-10,-3);
		PQ(-18,-12,-12,-18);
		PQ(-6,-22,0,-14);
		PQ(6,-22,12,-18);
		PQ(18,-12,10,-3);
		PEnd();
		PRect(-11,-1,11,-6);
	}
	PBase();
}

// ---------------------------------------------------------------- board

// Is sq the start / the end of a UI move?
int Movable(int sq)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		if(From(mv[UIPLY*MAXM+i])==sq)return 1;
	}
	return 0;
}

int Target(int from, int to)
{
	int n=mvN[UIPLY];
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		if(From(m)==from&&To(m)==to)return 1;
	}
	return 0;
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

void DrawBoard()
{
	Rect(BX-22,BY-22,8*SQ+44,8*SQ+44,0xff3c2a1c);
	Rect(BX-3,BY-3,8*SQ+6,8*SQ+6,0xff1e140c);
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			int col=0xffeed8b2;
			if(((r+c)&1)!=0)col=0xffb08460;
			Rect(BX+c*SQ,BY+r*SQ,SQ,SQ,col);
		}
	}
	char b2[4];
	b2[1]=0;
	for(int i=0;i<8;i++)
	{
		int c=i;
		int r=i;
		if(flip!=0)
		{
			c=7-i;
			r=7-i;
		}
		b2[0]='a'+c;
		TextC(b2,BX+i*SQ+SQ/2,BY+8*SQ+11,1.5,0xffd8c0a0,1.1);
		TextC(b2,BX+i*SQ+SQ/2,BY-11,1.5,0xffd8c0a0,1.1);
		b2[0]='8'-r;
		TextC(b2,BX-11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
		TextC(b2,BX+8*SQ+11,BY+i*SQ+SQ/2,1.5,0xffd8c0a0,1.1);
	}

	if(lastFrom>=0&&animOn==0)
	{
		Rect(SqX(lastFrom)-SQ/2,SqY(lastFrom)-SQ/2,SQ,SQ,0x50e8c040);
		Rect(SqX(lastTo)-SQ/2,SqY(lastTo)-SQ/2,SQ,SQ,0x68e8c040);
	}
	// a king in check glows red
	if(setup==0&&animOn==0&&InCheck(side)!=0)
	{
		int k=kpos[KI(side)];
		Circle(SqX(k),SqY(k),0,10,26,0xd0ff2010);
	}
	if(selSq>=0)Rect(SqX(selSq)-SQ/2,SqY(selSq)-SQ/2,SQ,SQ,0x7070c060);
}

void DrawPieces(float T, int mx, int my)
{
	float f=0;
	int af=-1;
	int at=-1;
	int arf=-1;          // castling: the rook's squares
	int art=-1;
	int acap=-1;         // the square of the piece being taken
	if(animOn!=0)
	{
		f=(T-animT0)/animDur;
		if(f>1)f=1;
		f=f*f*(3-2*f);
		af=From(aMove);
		at=To(aMove);
		if(b[at]!=0)acap=at;
		if((Flag(aMove)&1)!=0)acap=at+16*side;
		if((Flag(aMove)&2)!=0)
		{
			arf=af-4;
			art=af-1;
			if(at>af)
			{
				arf=af+3;
				art=af+1;
			}
		}
	}
	int dragging=0;
	if(selSq>=0&&dragOn!=0&&dragMoved!=0)dragging=1;
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			int sq=r*16+c;
			int p=b[sq];
			if(p==0)continue;
			if(sq==af||sq==arf)continue;
			if(dragging!=0&&sq==selSq)continue;
			int a=255;
			if(sq==acap)a=int(255*(1-f));
			if(a<=0)continue;
			DrawPiece(SqX(sq),SqY(sq),p,SQ,a);
		}
	}

	if(HumanTurn()!=0)
	{
		if(selSq<0)
		{
			// hovering over a piece that can move
			int hs=SqAt(mx,my);
			if(hs>=0)
			{
				if(Movable(hs)!=0)Frame(SqX(hs)-SQ/2+1.5,SqY(hs)-SQ/2+1.5,SQ-3,SQ-3,0xb050a040,1.5);
			}
		}
		else
		{
			// where the piece can go: dots, and rings around pieces to take
			int n=mvN[UIPLY];
			for(int i=0;i<n;i++)
			{
				int m=mv[UIPLY*MAXM+i];
				if(From(m)!=selSq)continue;
				int t=To(m);
				if(b[t]!=0)Circle(SqX(t),SqY(t),28,3,1.5,0x9030602a);
				else Circle(SqX(t),SqY(t),0,9,1.5,0x9030602a);
			}
		}
	}

	if(animOn!=0)
	{
		if(arf>=0)
		{
			float rx=SqX(arf)+(SqX(art)-SqX(arf))*f;
			float ry=SqY(arf)+(SqY(art)-SqY(arf))*f;
			DrawPiece(rx,ry,b[arf],SQ,255);
		}
		float x=SqX(af)+(SqX(at)-SqX(af))*f;
		float y=SqY(af)+(SqY(at)-SqY(af))*f;
		int p=b[af];
		if(Promo(aMove)!=0&&f>=1)p=Promo(aMove)*side;
		DrawPiece(x,y,p,SQ,255);
	}
	if(dragging!=0)
	{
		// lifted: bigger, with a shadow below
		Circle(mx+4,my+10,0,18,10,0x50000000);
		DrawPiece(mx,my,b[selSq],SQ*1.08,255);
	}
}

// the promotion choice: four squares from the target square inwards
int promoT[4];

int PromoSq(int i)
{
	int r=promoTo>>4;
	int dr=1;
	if(r==7)dr=-1;
	return promoTo+i*dr*16;
}

int PromoAt(int x, int y)
{
	int sq=SqAt(x,y);
	if(sq<0)return -1;
	for(int i=0;i<4;i++)
	{
		if(PromoSq(i)==sq)return i;
	}
	return -1;
}

void DrawPromo(int mx, int my)
{
	Rect(BX,BY,8*SQ,8*SQ,0x70000000);
	int h=PromoAt(mx,my);
	for(int i=0;i<4;i++)
	{
		int sq=PromoSq(i);
		float x=SqX(sq);
		float y=SqY(sq);
		int bg=0xffe8e0d0;
		if(i==h)bg=0xfffff0c0;
		Circle(x,y,0,SQ/2-3,1.5,bg);
		DrawPiece(x,y,promoT[i]*side,SQ*0.85,255);
	}
}

// ---------------------------------------------------------------- panel

#define B_NEW 0
#define B_UNDO 1
#define B_WHITE 2
#define B_BLACK 3
#define B_LEVEL 4
#define B_FLIP 5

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
	return "Flip board";
}

void Status(char* s, char* s2)
{
	s2[0]=0;
	if(setup!=0)
	{
		snprintf(s,64,"Set up, then Start");
		return;
	}
	if(gameOver==1)
	{
		snprintf(s,64,"Checkmate");
		if(winner>0)snprintf(s2,64,"White wins");
		else snprintf(s2,64,"Black wins");
		return;
	}
	if(gameOver>=2)
	{
		snprintf(s,64,"Draw");
		if(gameOver==2)snprintf(s2,64,"stalemate");
		if(gameOver==3)snprintf(s2,64,"50 moves, no capture or pawn move");
		if(gameOver==4)snprintf(s2,64,"the same position three times");
		if(gameOver==5)snprintf(s2,64,"neither side can mate");
		return;
	}
	if(thinking!=0)snprintf(s,64,"Computer thinks...");
	else if(side>0)snprintf(s,64,"White to move");
	else snprintf(s,64,"Black to move");
	if(animOn==0&&InCheck(side)!=0)snprintf(s2,64,"Check!");
}

// what each side has taken, as small pieces, and who is ahead
void DrawCaptured()
{
	int full[7];
	full[0]=0;full[1]=8;full[2]=2;full[3]=2;full[4]=2;full[5]=1;full[6]=1;
	int cnt[14];
	for(int i=0;i<14;i++)cnt[i]=0;
	int mat=0;
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)continue;
		int p=b[sq];
		if(p==0)continue;
		cnt[p+7]++;
		if(p>0&&p<KING)mat+=VAL[p];
		if(p<0&&p>-KING)mat-=VAL[-p];
	}
	// a tray of the light squares' colour, where both colours show
	Rect(PX,CAP_Y-16,PW,66,0xffeed8b2);
	Frame(PX,CAP_Y-16,PW,66,0xff7a5a3a,0.8);
	for(int row=0;row<2;row++)
	{
		// row 0: the black pieces White took, row 1: the white ones
		int s=-1;
		if(row==1)s=1;
		// a promoted pawn is not taken: the pieces above the starting
		// number came from pawns
		int extra=0;
		for(int t=KNIGHT;t<=QUEEN;t++)
		{
			int more=cnt[t*s+7]-full[t];
			if(more>0)extra+=more;
		}
		int gone[7];
		int n=0;
		int kinds=0;
		for(int t=PAWN;t<=QUEEN;t++)
		{
			gone[t]=full[t]-cnt[t*s+7];
			if(t==PAWN)gone[t]-=extra;
			if(gone[t]<0)gone[t]=0;
			n+=gone[t];
			if(gone[t]>0)kinds++;
		}
		// closer together when a row fills up (the lead needs room too)
		float step=16;
		float gap=6;
		if(n>0)
		{
			float room=PW-56-gap*(kinds-1);
			if(n*step>room)step=room/n;
		}
		float x=PX+16;
		float y=CAP_Y+1+row*30;
		for(int t=QUEEN;t>=PAWN;t--)
		{
			for(int i=0;i<gone[t];i++)
			{
				DrawPiece(x,y,t*s,30,255);
				x+=step;
			}
			if(gone[t]>0)x+=gap;
		}
		x+=4-step;
		int lead=mat;
		if(row==1)lead=-mat;
		if(lead>0)
		{
			char b2[16];
			snprintf(b2,16,"+%d",lead/100);
			Text(b2,x+8,y+5,1.5,0xff5a4030,1.1);
		}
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
	Text("CHESS",PX,BY+24,3.2,0xfff0d8a8,2.2);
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

	DrawCaptured();

	// the moves so far, a row per move pair; the last rows fit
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
			Text(line,PX+40+h*82,y,1.4,col,1.0);
		}
	}
}

// ---------------------------------------------------------------- input

// a human's move from-to: straight away, or after the choice of piece
void TryMove(int from, int to, float dur)
{
	int n=mvN[UIPLY];
	int found=0;
	int fm=0;
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		if(From(m)==from&&To(m)==to)
		{
			found++;
			fm=m;
		}
	}
	if(found==0)return;
	if(found==1)
	{
		StartMove(fm,dur);
		return;
	}
	promoOn=1;
	promoFrom=from;
	promoTo=to;
	promoDur=0;
	if(dur>0)promoDur=1;
	promoT[0]=QUEEN;
	promoT[1]=KNIGHT;
	promoT[2]=ROOK;
	promoT[3]=BISHOP;
	dragOn=0;
}

void OnPromo(int i)
{
	promoOn=0;
	if(i<0)
	{
		selSq=-1;
		return;
	}
	float dur=0;
	if(promoDur!=0)dur=0.15;
	StartMove(Mv(promoFrom,promoTo,promoT[i],0),dur);
}

// left button pressed on a square
void OnPress(int sq, int x, int y)
{
	if(HumanTurn()==0)return;
	if(sq<0)
	{
		selSq=-1;
		return;
	}
	if(selSq>=0&&sq!=selSq&&Target(selSq,sq)!=0)
	{
		TryMove(selSq,sq,0.15);
		return;
	}
	if(Movable(sq)!=0)
	{
		selSq=sq;
		dragOn=1;
		dragMoved=0;
		pressX=x;
		pressY=y;
		return;
	}
	selSq=-1;
}

// left button released: the end of a drag
void OnRelease(int sq)
{
	if(dragOn==0)return;
	dragOn=0;
	if(HumanTurn()==0)return;
	if(selSq<0)return;
	if(sq>=0&&sq!=selSq&&Target(selSq,sq)!=0)TryMove(selSq,sq,0);
}

void Apply(int i)
{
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
	selSq=-1;
	dragOn=0;
	promoOn=0;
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
	DrawBoard();
	DrawPieces(T,mx,my);
	DrawPanel(mx,my);
	if(promoOn!=0)DrawPromo(mx,my);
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

	InitChess();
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
				DoMove(aMove);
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
			if(promoOn!=0)
			{
				if(key==1000)OnPromo(-1);
				dirty=1;
				continue;
			}
			if(key=='n')OnButton(B_NEW);
			if(key==4013&&setup!=0)OnButton(B_NEW);   // Enter starts
			if(key=='u'||key==4008)Undo();
			if(key=='f')flip=1-flip;
			if(key==1000)
			{
				selSq=-1;
				dragOn=0;
			}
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
			else if(promoOn!=0)OnPromo(PromoAt(mx,my));
			else
			{
				int bt=BtnAt(mx,my);
				if(bt>=0)OnButton(bt);
				else OnPress(SqAt(mx,my),mx,my);
			}
			dirty=1;
		}
		if((mb&1)==0&&(prevMB&1)!=0)
		{
			OnRelease(SqAt(mx,my));
			dirty=1;
		}
		if(dragOn!=0&&dragMoved==0)
		{
			if(Abs(mx-pressX)+Abs(my-pressY)>4)dragMoved=1;
		}
		if((mb&4)!=0&&(prevMB&4)==0)
		{
			selSq=-1;
			dragOn=0;
			if(promoOn!=0)OnPromo(-1);
			dirty=1;
		}
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)
		{
			if(BtnAt(mx,my)!=BtnAt(prevMX,prevMY))dirty=1;
			if(dlg!=0&&DlgAt(mx,my)!=DlgAt(prevMX,prevMY))dirty=1;
			if(SqAt(mx,my)!=SqAt(prevMX,prevMY))dirty=1;
			if(dragOn!=0)dirty=1;
			if(promoOn!=0)dirty=1;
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
