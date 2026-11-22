// sudoku.cpp - Sudoku with generated puzzles in five levels of difficulty.
//
// Fill the grid so that every row, every column and every 3x3 box holds
// the digits 1 to 9 once. Click a cell to select it (or move with the
// arrow keys), then type 1-9, click a digit on the panel below the board,
// or right-click the cell (or click it again) for a menu of digits right
// beside it. 0, Delete or Backspace clear a cell, U or Z undoes.
// A digit that clashes with another one in its row, column or box is red.
//
// Pencil marks: with NOTES on (or the N key) the digits mark and unmark
// small notes in the cell instead of filling it, and the popup stays open
// to mark several; Shift+digit makes a note in either mode. Placing a
// digit removes it from the notes of every cell it sees, and the notes of
// the selected digit are highlighted. CLEAR on an empty cell wipes its notes.
// AUTO NOTES (or the A key) marks in every empty cell the digits that its
// row, column and box still allow; a cell that has notes already only loses
// the ones those rules forbid, so notes worked out by hand are kept. UNDO
// takes it back in one step.
//
// HELP (bottom right) greys out and disables the digits that are already
// in the selected cell's row, column or box, so only the digits the rules
// still allow can be entered. The puzzle is the same either way.
//
// Every puzzle is new, made at the start of a game (see "generator"):
//   1 What is it, a new game?
//   2 I know how to play it
//   3 Sometimes it can be tricky
//   4 Easy to learn, hard to master
//   5 Is it even possible?
// The game in progress (notes included), HELP, NOTES and the statistics are kept in
// sudoku.sav, so closing the window and coming back continues the game.
//
// Normally the window is unscaled, one pixel per unit. Run with -x2
// (Scinc sudoku.cpp -x2) for a window twice as big, e.g. on HiDPI screens: it is
// rendered at twice the resolution, so everything, strokes included, comes
// out sharp rather than magnified. The x2 button switches between the two any time.
//
// The game itself is in sudoku_core.h; sudoku_tui.cpp plays it in a text window
// on the Turbo Vision style desktop of claude/tui, with the same save file.

#include <stdio.h>

#define G_SCREEN_WIDTH 600
#define G_SCREEN_HEIGHT 774
#define G_SCREEN_SCALE 1  // unscaled; -x2 makes a window twice as big
#define G_SCREEN_MODE 1   // XShm: faster presents than mode 0 (plain XPutImage)

#include "graphics.h"
#include "../../ws.h"
#include "../../graphic/font.h"
#include "../../graphic/letters.h"
#include "../../graphic/gtext.h"

Graph g;
CFont* pfont=0;

typedef char* pchar;

#include "sudoku_core.h"

#define COL_BG      0xff1a1e28
#define COL_CELL    0xff252b39
#define COL_PEER    0xff2d3446
#define COL_SAME    0xff34496e
#define COL_SEL     0xff44639a
#define COL_THIN    0xff3a4256
#define COL_THICK   0xff8d97ad
#define COL_GIVEN   0xffeef1f7
#define COL_USER    0xff8cc0ff
#define COL_BAD     0xffff6b6b
#define COL_BTN     0xff3a4256
#define COL_ACCENT  0xff4f8a5b
#define COL_TEXT    0xffffffff
#define COL_DIM     0xff8a93a6
#define COL_OFF     0xff2a303d
#define COL_NOTE    0xff8a6d2c

#define KEY_UP 4000
#define KEY_DOWN 4001
#define KEY_LEFT 4002
#define KEY_RIGHT 4003
#define KEY_BACK 4008
#define KEY_DEL 4011
#define KEY_ENTER 4013
#define KEY_ENTER2 5013
#define KEY_ESC 1000

// rendering scale: 1 normally, 2 with -x2 (see Wordy)
float SC=1;
int scaleReq=0;    // the x2 button was pressed


// overlays
int menuOpen=0;    // level menu
int statsOpen=0;
int cardOpen=0;    // "Solved!" card
int popupOpen=0;
int popupCell=-1;
float popX=0;
float popY=0;

int genLevel=-1;   // a puzzle of this level is wanted
int genShown=0;    // the "making a puzzle" frame has been presented

void OnSolved()
{
	cardOpen=1;
	popupOpen=0;
}

void StartGame(int l)
{
	level=l;
	menuOpen=0;
	statsOpen=0;
	cardOpen=0;
	popupOpen=0;
	genLevel=l;      // made in the main loop once "Making a puzzle" shows
	genShown=0;
}

void MakePuzzle()
{
	NewPuzzle(genLevel);
	genLevel=-1;
}

// ---------------------------------------------------------------- layout

#define CELL 58
#define BOARD (CELL*9)
#define BX 39
#define BY 92

#define BTN_Y 10
#define BTN_H 28
#define BTN_W 100
#define NEWBTN_X 12
#define STATBTN_X (G_SCREEN_WIDTH-12-BTN_W)
#define X2BTN_W 40
#define X2BTN_X (STATBTN_X-8-X2BTN_W)   // x2: the window twice as big

// digit panel: 1..9 and a clear button
#define PAD_W 50
#define PAD_H 58
#define PAD_GAP 5
#define PAD_X 27.5
#define PAD_Y (BY+BOARD+16)

#define LOW_Y (PAD_Y+PAD_H+14)
#define LOW_H 32
#define UNDO_W 90
#define NOTES_W 116
#define AUTO_W 120
#define LOW_GAP ((PAD_W*10+PAD_GAP*9-UNDO_W-NOTES_W-AUTO_W-HELP_W)/3)
#define NOTES_X (PAD_X+UNDO_W+LOW_GAP)
#define AUTO_X (NOTES_X+NOTES_W+LOW_GAP)
#define MSG_Y (LOW_Y+LOW_H+20)   // messages and hints, under the buttons
#define HELP_W 130
#define HELP_X (G_SCREEN_WIDTH-PAD_X-HELP_W)

// the popup next to a cell
#define POP_B 44
#define POP_G 4
#define POP_PAD 8
#define POP_W (POP_PAD*2+POP_B*3+POP_G*2)
#define POP_H (POP_PAD*2+POP_B*3+POP_G*3+30)

// cards
#define MENU_W 480
#define MENU_ROW 58
#define MENU_H (96+NLEVELS*MENU_ROW+50)
#define MENU_X ((G_SCREEN_WIDTH-MENU_W)/2)
#define MENU_Y ((G_SCREEN_HEIGHT-MENU_H)/2)
#define CARD_BTN_W 150
#define CARD_BTN_H 34

#define STATS_W 540
#define STATS_H 380
#define STATS_X ((G_SCREEN_WIDTH-STATS_W)/2)
#define STATS_Y 170

#define WIN_W 400
#define WIN_H 250
#define WIN_X ((G_SCREEN_WIDTH-WIN_W)/2)
#define WIN_Y 230

int Over(float x, float y, float w, float h, int mx, int my)
{
	return mx>=x&&mx<x+w&&my>=y&&my<y+h;
}

int CellAt(int mx, int my)
{
	if(!Over(BX,BY,BOARD,BOARD,mx,my))return -1;
	int c=(mx-BX)/CELL;
	int r=(my-BY)/CELL;
	return r*9+c;
}

float PadX(int k)
{
	return PAD_X+k*(PAD_W+PAD_GAP);
}

// 1..9 a digit, 10 clear, -1 none
int PadAt(int mx, int my)
{
	for(int k=0;k<10;k++)
		if(Over(PadX(k),PAD_Y,PAD_W,PAD_H,mx,my))return k+1;
	return -1;
}

void OpenPopup(int i)
{
	popupOpen=1;
	popupCell=i;
	sel=i;
	float cx=BX+(i%9)*CELL;
	float cy=BY+(i/9)*CELL;
	popX=cx+CELL+6;
	if(popX+POP_W>G_SCREEN_WIDTH-6)popX=cx-6-POP_W;
	popY=cy+CELL/2-POP_H/2;
	if(popY<52)popY=52;
	if(popY+POP_H>G_SCREEN_HEIGHT-6)popY=G_SCREEN_HEIGHT-6-POP_H;
}

float PopBX(int d)
{
	return popX+POP_PAD+((d-1)%3)*(POP_B+POP_G);
}

float PopBY(int d)
{
	return popY+POP_PAD+((d-1)/3)*(POP_B+POP_G);
}

// 1..9 a digit, 10 clear, 0 inside but on no button, -1 outside
int PopupAt(int mx, int my)
{
	if(!Over(popX,popY,POP_W,POP_H,mx,my))return -1;
	for(int d=1;d<=9;d++)
		if(Over(PopBX(d),PopBY(d),POP_B,POP_B,mx,my))return d;
	if(Over(popX+POP_PAD,popY+POP_H-POP_PAD-30,POP_W-POP_PAD*2,30,mx,my))return 10;
	return 0;
}

float MenuRowY(int l)
{
	return MENU_Y+84+l*MENU_ROW;
}

float MenuBackY()
{
	return MENU_Y+MENU_H-CARD_BTN_H-16;
}

// ---------------------------------------------------------------- input

void NewGameButton()
{
	// mid-game the level menu opens on its own; BACK in it keeps the game
	menuOpen=1;
	statsOpen=0;
	cardOpen=0;
	popupOpen=0;
}

void Move(int dc, int dr)
{
	if(sel<0)
	{
		sel=40;
		return;
	}
	int r=(sel/9+dr+9)%9;
	int c=(sel%9+dc+9)%9;
	sel=r*9+c;
}

// Shift+1..9 (on a US layout) makes a note whatever the mode
int ShiftedDigit(int k)
{
	char* sh="!@#$%^&*(";
	for(int d=0;d<9;d++)
		if(k==sh[d])return d+1;
	return 0;
}

void OnKey(int k)
{
	if(genLevel>=0)return;
	if(k==KEY_ESC)
	{
		if(popupOpen)popupOpen=0;
		else if(statsOpen)statsOpen=0;
		else if(cardOpen)cardOpen=0;
		else if(menuOpen&&state!=ST_NONE)menuOpen=0;
		else sel=-1;
		return;
	}
	if(menuOpen)
	{
		if(k==KEY_UP)lastLevel=(lastLevel+NLEVELS-1)%NLEVELS;
		if(k==KEY_DOWN)lastLevel=(lastLevel+1)%NLEVELS;
		if(k>='1'&&k<'1'+NLEVELS)lastLevel=k-'1';
		if(k==KEY_ENTER||k==KEY_ENTER2)StartGame(lastLevel);
		return;
	}
	if(statsOpen)return;
	if(cardOpen)
	{
		if(k==KEY_ENTER||k==KEY_ENTER2)NewGameButton();
		return;
	}
	int target=sel;
	if(popupOpen)target=popupCell;
	int shifted=ShiftedDigit(k);
	if(k>='1'&&k<='9')
	{
		if(!noteMode)popupOpen=0;    // the popup stays up for more notes
		Put(target,k-'0');
	}
	else if(shifted>0)Note(target,shifted);
	else if(k=='0'||k==KEY_DEL||k==KEY_BACK||k==' ')
	{
		popupOpen=0;
		Enter(target,0);
	}
	else if(k=='n'||k=='N')
	{
		noteMode=1-noteMode;
		Save();
	}
	else if(k=='u'||k=='z'||k=='U'||k=='Z')Undo();
	else if(k=='a'||k=='A')
	{
		popupOpen=0;
		AutoNotes();
	}
	else if(k=='h'||k=='H')
	{
		help=1-help;
		Save();
	}
	else if(popupOpen)return;
	else if(k==KEY_UP)Move(0,-1);
	else if(k==KEY_DOWN)Move(0,1);
	else if(k==KEY_LEFT)Move(-1,0);
	else if(k==KEY_RIGHT)Move(1,0);
}

void MenuClick(int mx, int my)
{
	for(int l=0;l<NLEVELS;l++)
		if(Over(MENU_X+20,MenuRowY(l),MENU_W-40,MENU_ROW-8,mx,my))
		{
			StartGame(l);
			return;
		}
	if(state!=ST_NONE)
	{
		if(Over(MENU_X+(MENU_W-CARD_BTN_W)/2,MenuBackY(),CARD_BTN_W,CARD_BTN_H,mx,my))menuOpen=0;
		else if(!Over(MENU_X,MENU_Y,MENU_W,MENU_H,mx,my))menuOpen=0;
	}
}

float CardBtnY()
{
	return WIN_Y+WIN_H-CARD_BTN_H-20;
}

void CardClick(int mx, int my)
{
	if(Over(WIN_X+30,CardBtnY(),CARD_BTN_W,CARD_BTN_H,mx,my))cardOpen=0;
	else if(Over(WIN_X+WIN_W-30-CARD_BTN_W,CardBtnY(),CARD_BTN_W,CARD_BTN_H,mx,my))NewGameButton();
}

void StatsClick(int mx, int my)
{
	statsOpen=0;     // BACK, or anywhere else: there is nothing to press inside
}

void OnClick(int mx, int my, int right)
{
	if(Over(X2BTN_X,BTN_Y,X2BTN_W,BTN_H,mx,my))
	{
		scaleReq=1;    // done by the main loop, which owns the window
		return;
	}
	if(genLevel>=0)return;
	if(Over(NEWBTN_X,BTN_Y,BTN_W,BTN_H,mx,my))
	{
		if(menuOpen&&state!=ST_NONE)menuOpen=0;
		else NewGameButton();
		return;
	}
	if(Over(STATBTN_X,BTN_Y,BTN_W,BTN_H,mx,my))
	{
		statsOpen=1-statsOpen;
		popupOpen=0;
		return;
	}
	if(menuOpen)
	{
		MenuClick(mx,my);
		return;
	}
	if(statsOpen)
	{
		StatsClick(mx,my);
		return;
	}
	if(cardOpen)
	{
		CardClick(mx,my);
		return;
	}
	int wasOpen=popupOpen;
	if(popupOpen)
	{
		int p=PopupAt(mx,my);
		if(p==0)return;
		if(p>0)
		{
			if(p==10)p=0;
			// in notes mode the popup stays up to mark several digits
			if(!noteMode||p==0)popupOpen=0;
			if(Enabled(popupCell,p))Put(popupCell,p);
			return;
		}
		// a click outside closes the popup and goes on as a normal click
		popupOpen=0;
	}
	int i=CellAt(mx,my);
	if(i>=0)
	{
		if(Open(i)&&(right||(i==sel&&!wasOpen)))OpenPopup(i);
		else sel=i;
		return;
	}
	int d=PadAt(mx,my);
	if(d>0)
	{
		if(d==10)d=0;
		if(sel<0)Message("Select a cell first");
		else Put(sel,d);
		return;
	}
	if(Over(PAD_X,LOW_Y,UNDO_W,LOW_H,mx,my))
	{
		Undo();
		return;
	}
	if(Over(NOTES_X,LOW_Y,NOTES_W,LOW_H,mx,my))
	{
		noteMode=1-noteMode;
		Save();
		return;
	}
	if(Over(AUTO_X,LOW_Y,AUTO_W,LOW_H,mx,my))
	{
		AutoNotes();
		return;
	}
	if(Over(HELP_X,LOW_Y,HELP_W,LOW_H,mx,my))
	{
		help=1-help;
		Save();
		return;
	}
	sel=-1;
}

// ---------------------------------------------------------------- drawing

void RoundRect(float x, float y, float w, float h, float r)
{
	g.M(x,y+r);
	if(r>0)g.c(0,-r,r,-r,r,-r);
	g.l(w-r*2,0);
	if(r>0)g.c(r,0,r,r,r,r);
	g.l(0,h-r*2);
	if(r>0)g.c(0,r,-r,r,-r,r);
	g.l(-w+r*2,0);
	if(r>0)g.c(-r,0,-r,-r,-r,-r);
	g.close();
}

void FillBox(float x, float y, float w, float h, float r, int c)
{
	g.clear();
	RoundRect(x,y,w,h,r);
	g.fin();
	g.rgba32(c);
	g.fill1();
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

float TextW(char* s, float sc)
{
	return (TextLen(s)*6-2)*sc;
}

// centred on (cx,cy)
void TextC(char* s, float cx, float cy, float sc, int c, float r)
{
	Text(s,cx-TextW(s,sc)/2,cy+4.5*sc,sc,c,r);
}

void Digit(int d, float cx, float cy, float sc, int c, float r)
{
	g.clear();
	DrawGlyph(g,*pfont,'0'+d,cx-2*sc,cy+4.5*sc,sc,sc);
	g.fin();
	g.rgba32(c);
	Stroke(r,2.);
}

void Button(char* s, float x, float y, float w, float h, int c, int mx, int my)
{
	FillBox(x,y,w,h,5,c);
	if(Over(x,y,w,h,mx,my))FillBox(x,y,w,h,5,0x20ffffff);
	TextC(s,x+w/2,y+h/2,1.4,COL_TEXT,1.2);
}

// a card over a darkened screen
void Card(float x, float y, float w, float h)
{
	FillBox(0,0,G_SCREEN_WIDTH,G_SCREEN_HEIGHT,0,0x99000000);
	FillBox(x+4,y+6,w,h,12,0x60000000);
	FillBox(x,y,w,h,12,0xff2a3142);
	FillBox(x+1,y+1,w-2,h-2,11,0xff222838);
}

float Clamp01(float x)
{
	if(x<0)return 0;
	if(x>1)return 1;
	return x;
}

int Mix(int a, int b, float t)
{
	int r=0;
	for(int s=0;s<32;s+=8)
	{
		int ca=(a>>s)&255;
		int cb=(b>>s)&255;
		r|=(int(ca+(cb-ca)*t)&255)<<s;
	}
	return r;
}

void Pips(int l, float x, float cy, int on, int off)
{
	for(int k=0;k<NLEVELS;k++)
	{
		int c=off;
		if(k<=l)c=on;
		FillBox(x+k*13,cy-4.5,9,9,4.5,c);
	}
}

void DrawClock()
{
	char s[16];
	TimeText(Elapsed(),s);
	int c=COL_TEXT;
	if(state==ST_SOLVED)c=COL_USER;
	Text(s,BX+BOARD-TextW(s,1.8),70+8.1,1.8,c,1.3);
}

// The clock ticks once a second while the rest of the screen stays still:
// then only its corner is cleared and drawn again, which costs a fraction
// of a full frame. Not under an overlay, which would have to be redrawn too.
int ClockOnly()
{
	return state==ST_PLAY&&!menuOpen&&!statsOpen&&!cardOpen&&!popupOpen&&genLevel<0;
}

void RedrawClock()
{
	FillBox(BX+BOARD-130,56,132,30,0,COL_BG);
	DrawClock();
}

void DrawHeader(int mx, int my)
{
	TextC("SUDOKU",G_SCREEN_WIDTH/2,26,3.0,COL_TEXT,2.);
	FillBox(0,48,G_SCREEN_WIDTH,1,0,COL_THIN);
	Button("NEW GAME",NEWBTN_X,BTN_Y,BTN_W,BTN_H,COL_BTN,mx,my);
	Button("STATISTICS",STATBTN_X,BTN_Y,BTN_W,BTN_H,COL_BTN,mx,my);
	if(SC==2)Button("x2",X2BTN_X,BTN_Y,X2BTN_W,BTN_H,COL_ACCENT,mx,my);
	else Button("x2",X2BTN_X,BTN_Y,X2BTN_W,BTN_H,COL_BTN,mx,my);
	if(state==ST_NONE)return;
	Pips(level,BX,70,COL_USER,COL_THIN);
	Text(levelName[level],BX+72,70+6.3,1.4,COL_DIM,1.1);
	DrawClock();
}

void DrawBoard(float T)
{
	int sv=0;
	if(sel>=0)sv=cell[sel];
	for(int i=0;i<81;i++)
	{
		float x=BX+(i%9)*CELL;
		float y=BY+(i/9)*CELL;
		int c=COL_CELL;
		if(sel>=0&&state!=ST_NONE)
		{
			if(Sees(i,sel))c=COL_PEER;
			if(sv!=0&&cell[i]==sv)c=COL_SAME;
			if(i==sel)c=COL_SEL;
		}
		if(i==flashCell&&T-flashT<0.8)c=Mix(0xff8a3434,c,Clamp01((T-flashT)/0.8));
		if(state==ST_SOLVED)
		{
			// a wave of light across the board, corner to corner
			float u=(T-winT)*1.4-((i/9)+(i%9))/16.0;
			if(u>0&&u<1)c=Mix(c,0xff5f86c8,sin(u*3.14159));
		}
		FillBox(x,y,CELL,CELL,0,c);
	}
	for(int k=1;k<9;k++)
	{
		if(k%3==0)continue;
		FillBox(BX+k*CELL-0.5,BY,1,BOARD,0,COL_THIN);
		FillBox(BX,BY+k*CELL-0.5,BOARD,1,0,COL_THIN);
	}
	for(int k=0;k<=3;k++)
	{
		FillBox(BX+k*CELL*3-1.5,BY-1.5,3,BOARD+3,0,COL_THICK);
		FillBox(BX-1.5,BY+k*CELL*3-1.5,BOARD+3,3,0,COL_THICK);
	}
	if(state==ST_NONE)return;
	for(int i=0;i<81;i++)
	{
		if(cell[i]!=0||notes[i]==0)continue;
		for(int d=1;d<=9;d++)
		{
			if(!(notes[i]&(1<<(d-1))))continue;
			float nx=BX+(i%9)*CELL+CELL/6.0+((d-1)%3)*(CELL/3.0);
			float ny=BY+(i/9)*CELL+CELL/6.0+((d-1)/3)*(CELL/3.0);
			int c=0xff9aa6be;
			if(d==sv)
			{
				// notes of the selected digit stand out
				FillBox(nx-8.5,ny-8.5,17,17,4,0xff4a6aa4);
				c=COL_TEXT;
			}
			Digit(d,nx,ny,1.3,c,1.05);
		}
	}
	for(int i=0;i<81;i++)
	{
		int d=cell[i];
		if(d==0)continue;
		float cx=BX+(i%9)*CELL+CELL/2;
		float cy=BY+(i/9)*CELL+CELL/2;
		int c=COL_USER;
		if(given[i])c=COL_GIVEN;
		if(!Fits(i,d))c=COL_BAD;     // a clue too, when a wrong digit clashes with it
		Digit(d,cx,cy,3.1,c,2.1);
	}
}

void DrawPad(int mx, int my)
{
	for(int k=0;k<10;k++)
	{
		float x=PadX(k);
		int d=k+1;
		if(d==10)d=0;
		int on=state==ST_PLAY;
		if(on&&sel>=0)on=Enabled(sel,d);
		int c=COL_BTN;
		if(!on)c=COL_OFF;
		if(on&&noteMode&&d!=0&&sel>=0&&(notes[sel]&(1<<(d-1))))c=COL_NOTE;
		FillBox(x,PAD_Y,PAD_W,PAD_H,7,c);
		if(on&&Over(x,PAD_Y,PAD_W,PAD_H,mx,my))FillBox(x,PAD_Y,PAD_W,PAD_H,7,0x20ffffff);
		int tc=COL_TEXT;
		if(!on)tc=0xff4a5266;
		if(d==0)
		{
			TextC("CLEAR",x+PAD_W/2,PAD_Y+PAD_H/2,1.15,tc,1.1);
			continue;
		}
		Digit(d,x+PAD_W/2,PAD_Y+PAD_H/2-3,2.8,tc,1.9);
		// how many of this digit are still to place
		int left=9-Count(d);
		if(state!=ST_NONE&&left>0)
		{
			char s[4];
			snprintf(s,3,"%i",left);
			int lc=COL_DIM;
			if(!on)lc=0xff4a5266;
			TextC(s,x+PAD_W/2,PAD_Y+PAD_H-9,1.0,lc,1.0);
		}
	}
}

void DrawLow(float T, int mx, int my)
{
	Button("UNDO",PAD_X,LOW_Y,UNDO_W,LOW_H,COL_BTN,mx,my);
	if(noteMode)Button("NOTES: ON",NOTES_X,LOW_Y,NOTES_W,LOW_H,COL_NOTE,mx,my);
	else Button("NOTES: OFF",NOTES_X,LOW_Y,NOTES_W,LOW_H,COL_BTN,mx,my);
	Button("AUTO NOTES",AUTO_X,LOW_Y,AUTO_W,LOW_H,COL_BTN,mx,my);
	int c=COL_BTN;
	if(help)c=COL_ACCENT;
	if(help)Button("HELP: ON",HELP_X,LOW_Y,HELP_W,LOW_H,c,mx,my);
	else Button("HELP: OFF",HELP_X,LOW_Y,HELP_W,LOW_H,c,mx,my);
	float cx=G_SCREEN_WIDTH/2;
	float cy=MSG_Y;
	if(T-msgT<2.5)
	{
		int a=255*Clamp01((2.5-(T-msgT))/0.4);
		TextC(msg,cx,cy,1.1,(a<<24)|0xffd27a,1.0);
	}
	else if(state==ST_PLAY&&noteMode)TextC("digits mark notes",cx,cy,1.1,0xffb09a6a,1.0);
	else if(state==ST_PLAY)TextC("right-click: digit menu",cx,cy,1.1,0xff5d667a,1.0);
}

void DrawPopup(int mx, int my)
{
	FillBox(popX+3,popY+5,POP_W,POP_H,10,0x70000000);
	int frame=0xff4a5470;
	if(noteMode)frame=0xffc9a24a;    // notes mode: the popup marks notes
	FillBox(popX,popY,POP_W,POP_H,10,frame);
	FillBox(popX+1,popY+1,POP_W-2,POP_H-2,9,0xff2a3142);
	for(int d=1;d<=10;d++)
	{
		float x=popX+POP_PAD;
		float y=popY+POP_H-POP_PAD-30;
		float w=POP_W-POP_PAD*2;
		float h=30;
		if(d<10)
		{
			x=PopBX(d);
			y=PopBY(d);
			w=POP_B;
			h=POP_B;
		}
		int v=d;
		if(v==10)v=0;
		int on=Enabled(popupCell,v);
		int c=COL_BTN;
		if(!on)c=COL_OFF;
		if(v!=0&&cell[popupCell]==v)c=COL_SEL;
		if(v!=0&&noteMode&&(notes[popupCell]&(1<<(v-1))))c=COL_NOTE;
		FillBox(x,y,w,h,6,c);
		if(on&&Over(x,y,w,h,mx,my))FillBox(x,y,w,h,6,0x20ffffff);
		int tc=COL_TEXT;
		if(!on)tc=0xff4a5266;
		if(v==0)TextC("CLEAR",x+w/2,y+h/2,1.2,tc,1.1);
		else Digit(v,x+w/2,y+h/2,2.4,tc,1.7);
	}
}

void DrawMenu(int mx, int my)
{
	Card(MENU_X,MENU_Y,MENU_W,MENU_H);
	TextC("New game",G_SCREEN_WIDTH/2,MENU_Y+30,2.4,COL_TEXT,1.7);
	TextC("choose how hard it is",G_SCREEN_WIDTH/2,MENU_Y+60,1.2,COL_DIM,1.0);
	for(int l=0;l<NLEVELS;l++)
	{
		float x=MENU_X+20;
		float y=MenuRowY(l);
		float w=MENU_W-40;
		float h=MENU_ROW-8;
		int c=COL_BTN;
		if(l==lastLevel)c=0xff3d5584;
		FillBox(x,y,w,h,8,c);
		if(Over(x,y,w,h,mx,my))FillBox(x,y,w,h,8,0x20ffffff);
		Pips(l,x+18,y+h/2,COL_USER,0xff283044);
		Text(levelName[l],x+100,y+h/2+7.2,1.6,COL_TEXT,1.25);
	}
	if(state!=ST_NONE)
		Button("BACK",MENU_X+(MENU_W-CARD_BTN_W)/2,MenuBackY(),CARD_BTN_W,CARD_BTN_H,COL_BTN,mx,my);
	else TextC("1-5 or the arrows and Enter work too",G_SCREEN_WIDTH/2,MenuBackY()+CARD_BTN_H/2,1.1,COL_DIM,1.0);
}

void DrawStats(int mx, int my)
{
	Card(STATS_X,STATS_Y,STATS_W,STATS_H);
	TextC("Statistics",G_SCREEN_WIDTH/2,STATS_Y+34,2.4,COL_TEXT,1.7);
	float c1=STATS_X+375;
	float c2=STATS_X+440;
	float c3=STATS_X+500;
	float y=STATS_Y+80;
	TextC("PLAYED",c1,y,1.1,COL_DIM,1.0);
	TextC("SOLVED",c2,y,1.1,COL_DIM,1.0);
	TextC("BEST",c3,y,1.1,COL_DIM,1.0);
	for(int l=0;l<NLEVELS;l++)
	{
		y=STATS_Y+118+l*44;
		FillBox(STATS_X+16,y-20,STATS_W-32,40,6,0xff2a3142);
		Pips(l,STATS_X+28,y,COL_USER,0xff3a4256);
		Text(levelName[l],STATS_X+100,y+5.85,1.3,COL_TEXT,1.1);
		char s[16];
		snprintf(s,15,"%i",played[l]);
		TextC(s,c1,y,1.5,COL_TEXT,1.2);
		snprintf(s,15,"%i",solved[l]);
		TextC(s,c2,y,1.5,COL_TEXT,1.2);
		if(best[l]>0)TimeText(best[l],s);
		else snprintf(s,15,"-");
		TextC(s,c3,y,1.5,COL_TEXT,1.2);
	}
	Button("BACK",(G_SCREEN_WIDTH-CARD_BTN_W)/2,STATS_Y+STATS_H-CARD_BTN_H-14,CARD_BTN_W,CARD_BTN_H,COL_BTN,mx,my);
}

void DrawCard(float T, int mx, int my)
{
	Card(WIN_X,WIN_Y,WIN_W,WIN_H);
	TextC("Solved!",G_SCREEN_WIDTH/2,WIN_Y+42,3.4,COL_TEXT,2.2);
	Pips(level,G_SCREEN_WIDTH/2-30,WIN_Y+86,COL_USER,COL_THIN);
	TextC(levelName[level],G_SCREEN_WIDTH/2,WIN_Y+108,1.4,COL_DIM,1.1);
	char t[16];
	TimeText(playTime,t);
	char s[48];
	snprintf(s,47,"in %s",t);
	TextC(s,G_SCREEN_WIDTH/2,WIN_Y+142,2.0,COL_TEXT,1.5);
	if(newBest)TextC("best time so far!",G_SCREEN_WIDTH/2,WIN_Y+170,1.3,0xffffd27a,1.1);
	Button("LOOK",WIN_X+30,CardBtnY(),CARD_BTN_W,CARD_BTN_H,COL_BTN,mx,my);
	Button("NEW GAME",WIN_X+WIN_W-30-CARD_BTN_W,CardBtnY(),CARD_BTN_W,CARD_BTN_H,COL_ACCENT,mx,my);
}

void DrawMaking(float T)
{
	Card(150,320,300,110);
	TextC("Making a puzzle",G_SCREEN_WIDTH/2,350,1.8,COL_TEXT,1.4);
	TextC(levelName[genLevel],G_SCREEN_WIDTH/2,388,1.3,COL_DIM,1.1);
	Pips(genLevel,G_SCREEN_WIDTH/2-30,410,COL_USER,COL_THIN);
}

void Draw(int mx, int my)
{
	float T=Time();
	g.rgba32(COL_BG);
	g.FillRT();
	DrawHeader(mx,my);
	DrawBoard(T);
	DrawPad(mx,my);
	DrawLow(T,mx,my);
	if(popupOpen)DrawPopup(mx,my);
	if(cardOpen&&T-winT>1.2)DrawCard(T,mx,my);
	if(menuOpen&&genLevel<0)DrawMenu(mx,my);
	if(statsOpen)DrawStats(mx,my);
	if(genLevel>=0)DrawMaking(T);
}

// ---------------------------------------------------------------- main

int Animating(float T)
{
	if(state==ST_SOLVED&&T-winT<2.0)return 1;
	if(T-flashT<0.9)return 1;
	if(T-msgT<2.6)return 1;
	return quitReq!=0;      // ws.h draws its quit prompt in Present
}

// slow changes: the clock (see ClockOnly)
int Look(float T)
{
	return int(Elapsed());
}

// The x2 button switches between the unscaled window and one twice as big, rendered at
// twice the resolution (-x2 starts with the big one). The layout stays in
// logical units: only the window, the transform and SC change.
float winSC=1;     // the scale of the window we have now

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

	SudokuInit();
	Load();
	if(state==ST_NONE)menuOpen=1;

	int prevMB=0;
	int prevMX=-1;
	int prevMY=-1;
	int prevLook=-1;
	float lastPresent=0;
	int dirty=1;
	int wasAnim=0;
	while(true)
	{
		float T=Time();
		if(genLevel>=0&&genShown)
		{
			MakePuzzle();
			dirty=1;
		}

		int key;
		int press;
		while(GetKeyEvent(key,press))
		{
			if(press>0)OnKey(key);
			dirty=1;
		}

		int mx;
		int my;
		int mb;
		GetMouseState(mx,my,mb);
		mx=mx/SC;
		my=my/SC;
		if((mb&1)&&!(prevMB&1))OnClick(mx,my,0);
		if(scaleReq)
		{
			scaleReq=0;
			SetScale(3-SC);
			dirty=1;
		}
		if((mb&4)&&!(prevMB&4))OnClick(mx,my,1);
		if(mx!=prevMX||my!=prevMY||mb!=prevMB)dirty=1;
		prevMB=mb;
		prevMX=mx;
		prevMY=my;

		int look=Look(T);
		int tick=look!=prevLook;
		prevLook=look;

		int anim=Animating(T);
		if(wasAnim&&!anim)dirty=1;
		wasAnim=anim;
		if(cardOpen&&T-winT>1.2&&T-winT<1.3)dirty=1;

		if(dirty||anim)
		{
			Draw(mx,my);
			Present();
			if(genLevel>=0)genShown=1;
			lastPresent=T;
			dirty=0;
			Wait(0.01);
		}
		else if(tick&&ClockOnly())
		{
			RedrawClock();
			Present();
			lastPresent=T;
			Wait(0.01);
		}
		else if(tick)dirty=1;     // drawn in full on the next pass
		else
		{
			// nothing changed: keep the events flowing and, every few
			// seconds, show the frame again in case the window was covered
			// (the runtime reports no expose event). Showing a still frame
			// is the main idle cost, more so in the x2 window, so not often.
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
