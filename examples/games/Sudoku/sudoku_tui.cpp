// Sudoku in a text window: the game of sudoku_core.h on the desktop of claude/tui.
//
// The same game as sudoku.cpp, with the same puzzles, rules, keys and save file.
// A cell is 7 columns by 3 rows, room for its nine pencil marks in a 3x3 square;
// a filled cell shows its digit drawn in heavy box lines. Click a cell to select it
// (or move with the arrow keys), then type 1-9 or click a digit on the pad beside
// the board; right-click the cell, click it again or press Enter for a menu of
// digits right beside it. 0, Delete, Backspace or Space clear a cell, U or Z undoes,
// N switches notes, Shift+digit makes a note, A marks automatic notes, H switches
// HELP (see sudoku.cpp for what they do).
//
//   ../../claude/tui/build_so.sh    once, builds the terminal library
//   Scinc sudoku_tui.cpp            from this folder, in a terminal of 98x35 or more
//   Scinc sudoku_tui_gfx.cpp        the same in a graphic window
#include <stdio.h>

#define TERM_DL "../../claude/tui/term_dl"
#define TVAPP_DRAW
#define TVAPP_KEY
#define TVAPP_MOUSE
#define TVAPP_COMMAND
#define TVAPP_BUTTON
#define TVAPP_TICK
#define TVAPP_CLOSED
#define TVAPP_LISTITEM
#define TVAPP_PIXELS
#define TVAPPS_TOOLS                                // only the theme editor (and hex viewer)
#define TE_FILE "../../claude/tui/tvthemes.cfg"     // the themes are shared with tvdemo and t2fc
#define TE_OLDFILE "../../claude/tui/tvtheme.cfg"
// Scinc looks for a header's own #include files in the folder of this program,
// so the desktop's headers come here one by one, each before the one that needs it.
#include "../../claude/tui/term.h"
#include "../../claude/tui/tv.h"
#include "../../claude/tui/tvapp.h"
#include "../../claude/tui/tvapps.h"
#include "sudoku_core.h"

#define CM_QUIT 100
#define CM_NEWGAME 101
#define CM_STATS 102
#define CM_UNDO 103
#define CM_NOTES 104
#define CM_AUTO 105
#define CM_HELP 106
#define CM_APPEAR 107
#define CM_THEMEED 108
#define CM_LEVEL 110   // CM_LEVEL+l in the level dialog
#define CM_THEMEPICK 120   // the Appearance dialog's combo boxes, shown at once
#define CM_DESKPICK 121

#define W_GAME 1

// the window: the board on the left, the pad and the buttons on the right
#define CW 7           // a cell
#define CH 3
#define BX 2           // the board's top left corner, inside the window
#define BY 1
#define BOARD_W (9*CW+4)
#define BOARD_H (9*CH+4)
#define PX (BX+BOARD_W+2)   // the panel
#define PANEL_W 25
#define PAD_Y 5             // the 3x3 digit pad, tiles of CW x CH, 2 columns and
#define TILE_GX (CW+2)      // a row apart
#define TILE_GY (CH+1)
#define CLEAR_Y (PAD_Y+3*TILE_GY)
#define BTN_Y (CLEAR_Y+2)
#define BTN_W 12
#define MSG_Y (BTN_Y+9)
#define GAME_W (PX+PANEL_W+2)
#define GAME_H (BOARD_H+2)

// the popup of digits beside a cell: 3 by 3 digits of 3 columns and CLEAR, framed
#define POP_W 13
#define POP_H 6

// colours, background<<4 | foreground
#define BG_CELL0 0x0
#define BG_CELL1 0x8
#define BG_PEER 0x1
#define BG_SAME 0x5
#define BG_SEL 0x2
#define BG_FLASH 0x4
#define BG_WAVE 0x3
#define FG_GIVEN 0xF
#define FG_USER 0xE
#define FG_BAD 0xC
#define FG_NOTE 0x7
#define AT_LINES 0x07
#define AT_TEXT 0x70
#define AT_DIM 0x78
#define AT_MSG 0x74
#define AT_NOTEHINT 0x76
#define AT_TILE 0x1F
#define AT_TILE_OFF 0x87
#define AT_TILE_NOTE 0x6F
#define AT_TILE_COUNT 0x1B

int gameWin=-1;
int notesBtn=-1;
int helpBtn=-1;

int cpopOpen=0;
int cpopCell=-1;
int cpopX=0;        // window coordinates of the popup
int cpopY=0;

int solvedShown=1;  // the "Solved!" dialog was shown for the game solved
int lastSec=-1;     // the clock's second, as last drawn
int ticking=0;      // TvAppTick is running (a dialog from it runs the loop again)

// ---------------------------------------------------------------- big digits
//
// 5 columns by 3 rows in heavy box lines: a b c d are the corners ┏ ┓ ┗ ┛, e f
// the tees ┣ ┫, g ┻, - and | the lines, < ^ > v their halves ╸ ╹ ╺ ╻.

// (One string: Scinc mixes up an array of literals when some of them repeat.)
char* bigFont=
	"               "
	" >b    |   >g< "
	">---ba---dc---<"
	">---b >--f>---d"
	"v   vc---f    ^"
	"a---<c---b>---d"
	"a---<e---bc---d"
	">---b    |    ^"
	"a---be---fc---d"
	"a---bc---f>---d";

int BoxChar(int c)
{
	if(c=='-')return 0x2501;
	if(c=='|')return 0x2503;
	if(c=='a')return 0x250F;
	if(c=='b')return 0x2513;
	if(c=='c')return 0x2517;
	if(c=='d')return 0x251B;
	if(c=='e')return 0x2523;
	if(c=='f')return 0x252B;
	if(c=='g')return 0x253B;
	if(c=='<')return 0x2578;
	if(c=='^')return 0x2579;
	if(c=='>')return 0x257A;
	if(c=='v')return 0x257B;
	return ' ';
}

// digit d with its top left corner at x,y
void BigDigit(int d, int x, int y, int at)
{
	for(int r=0;r<3;r++)
		for(int k=0;k<5;k++)TvPut(x+k,y+r,BoxChar(bigFont[d*15+r*5+k]),at);
}

// ---------------------------------------------------------------- layout

// the top left corner of cell i, in window coordinates
int CellX(int i)
{
	int c=i%9;
	return BX+1+c*CW+c/3;
}

int CellY(int i)
{
	int r=i/9;
	return BY+1+r*CH+r/3;
}

// the cell at window coordinates x,y, or -1
int CellAt(int x, int y)
{
	for(int i=0;i<81;i++)
	{
		int cx=CellX(i);
		int cy=CellY(i);
		if((x>=cx)&&(x<cx+CW)&&(y>=cy)&&(y<cy+CH))return i;
	}
	return -1;
}

int TileX(int d)
{
	return PX+((d-1)%3)*TILE_GX;
}

int TileY(int d)
{
	return PAD_Y+((d-1)/3)*TILE_GY;
}

// 1..9 a digit of the pad, 10 its CLEAR bar, -1 none
int PadAt(int x, int y)
{
	for(int d=1;d<=9;d++)
		if((x>=TileX(d))&&(x<TileX(d)+CW)&&(y>=TileY(d))&&(y<TileY(d)+CH))return d;
	if((x>=PX)&&(x<PX+PANEL_W)&&(y==CLEAR_Y))return 10;
	return -1;
}

void OpenPopup(int i)
{
	cpopOpen=1;
	cpopCell=i;
	sel=i;
	int cx=CellX(i);
	cpopX=cx+CW+1;
	if(cpopX+POP_W>BX+BOARD_W)cpopX=cx-1-POP_W;
	cpopY=CellY(i)+1-POP_H/2;
	if(cpopY<BY)cpopY=BY;
	if(cpopY+POP_H>BY+BOARD_H)cpopY=BY+BOARD_H-POP_H;
	tvDirty=1;
}

int PopBX(int d)
{
	return cpopX+1+((d-1)%3)*4;
}

int PopBY(int d)
{
	return cpopY+1+(d-1)/3;
}

// 1..9 a digit, 10 clear, 0 inside but on no button, -1 outside
int PopupAt(int x, int y)
{
	if((x<cpopX)||(x>=cpopX+POP_W)||(y<cpopY)||(y>=cpopY+POP_H))return -1;
	for(int d=1;d<=9;d++)
		if((x>=PopBX(d))&&(x<PopBX(d)+3)&&(y==PopBY(d)))return d;
	if((x>cpopX)&&(x<cpopX+POP_W-1)&&(y==cpopY+4))return 10;
	return 0;
}

// ---------------------------------------------------------------- dialogs

void ShowMaking(int l)
{
	int w=36;
	int win=TvNewCentered(0,"Sudoku",w,7,WF_DIALOG);
	TvAdd(win,C_LABEL,(w-15)/2,2,15,1,"Making a puzzle",0);
	int n=StrLen(levelName[l]);
	TvAdd(win,C_LABEL,(w-n)/2,4,n,1,levelName[l],0);
	TvRedraw();
	NewPuzzle(l);
	TvClose(win);
	solvedShown=0;
	cpopOpen=0;
}

// the level dialog; returns 0 if it was cancelled
int ChooseLevel()
{
	int w=40;
	int h=NLEVELS*2+7;
	int win=TvNewCentered(0,"New game",w,h,WF_DIALOG);
	TvAdd(win,C_LABEL,(w-21)/2,2,21,1,"Choose how hard it is",0);
	for(int l=0;l<NLEVELS;l++)
	{
		char s[48];
		snprintf(&s[0],48,"~%i~ %s",l+1,levelName[l]);
		int b=TvAdd(win,C_BUTTON,3,4+l*2,w-6,2,&s[0],CM_LEVEL+l);
		if(l==lastLevel)
		{
			tvCtl[b].isDefault=1;
			tvWin[win].focus=b;
		}
	}
	int r=TvExec(win);
	TvClose(win);
	if((r<CM_LEVEL)||(r>=CM_LEVEL+NLEVELS))return 0;
	ShowMaking(r-CM_LEVEL);
	return 1;
}

void NewGame()
{
	if(!ChooseLevel())
		if(state==ST_NONE)Message("F2 starts a new game");
}

void ShowStats()
{
	char s[800];
	int n=snprintf(&s[0],800,"%-32s %6s %6s %7s\n","","PLAYED","SOLVED","BEST");
	for(int l=0;l<NLEVELS;l++)
	{
		char t[16];
		if(best[l]>0)TimeText(best[l],&t[0]);
		else snprintf(&t[0],16,"-");
		n=n+snprintf(&s[n],800-n,"\n%i  %-29s %6i %6i %7s",l+1,levelName[l],played[l],solved[l],&t[0]);
	}
	TvMessage("Statistics",&s[0],0);
}

void ShowSolved()
{
	char t[16];
	TimeText(playTime,&t[0]);
	char s[200];
	if(newBest)snprintf(&s[0],200,"%s\n\nin %s\nbest time so far!",levelName[level],&t[0]);
	else snprintf(&s[0],200,"%s\n\nin %s",levelName[level],&t[0]);
	if(TvChoose("Solved!",&s[0],"~N~ew game|~L~ook")==0)NewGame();
}

void OnSolved()
{
	cpopOpen=0;
	solvedShown=0;
	tvDirty=1;
}

// ---------------------------------------------------------------- commands

void ToggleNotes()
{
	noteMode=1-noteMode;
	Save();
}

void ToggleHelp()
{
	help=1-help;
	Save();
}

// ---------------------------------------------------------------- appearance
//
// The colour themes of tvdemo (Classic blue built in, the rest in tvthemes.cfg,
// which the theme editor writes), the desktop's pattern and the gradient's colours.
// sudoku_tui.cfg keeps the choice, as key = value lines.

#define CFG_FILE "sudoku_tui.cfg"
int prefTheme=0;
char prefThemeName[TE_NAMELEN];   // the theme the file names, found once the themes are loaded
int prefsThemeCtl=-1;             // the theme combo box of the open Appearance dialog

// the number after "key =" in line s, or -1 when s is not that key
int CfgInt(char* s, char* key, int hex)
{
	int n=StrLen(key);
	for(int i=0;i<n;i++)
		if(s[i]!=key[i])return -1;
	int i=n;
	while((s[i]==' ')||(s[i]=='='))i++;
	int v=0;
	int any=0;
	while(true)
	{
		int c=s[i];
		int d=-1;
		if((c>='0')&&(c<='9'))d=c-'0';
		if(hex)
		{
			if((c>='a')&&(c<='f'))d=c-'a'+10;
			if((c>='A')&&(c<='F'))d=c-'A'+10;
		}
		if(d<0)break;
		if(hex)v=v*16+d;
		else v=v*10+d;
		any=1;
		i++;
	}
	if(!any)return -1;
	return v;
}

void PrefsLoad()
{
	prefThemeName[0]=0;
	FILE* f=fopen(CFG_FILE,"rb");
	if(f==0)return;
	char s[200];
	while(true)
	{
		s[0]=0;
		fgets(s,199,f);
		if(s[0]==0)break;
		if((s[0]=='t')&&(s[1]=='h')&&(s[2]=='e'))
		{
			// theme = its name
			int i=5;
			while((s[i]==' ')||(s[i]=='='))i++;
			int o=0;
			while((s[i]!=0)&&(s[i]!=10)&&(s[i]!=13)&&(o<TE_NAMELEN-1))
			{
				prefThemeName[o]=s[i];
				o++;
				i++;
			}
			prefThemeName[o]=0;
		}
		int v=CfgInt(s,"desktop",0);
		if((v>=0)&&(v<TE_DESKN))teDeskPick=v;
		v=CfgInt(s,"gradient_top",1);
		if(v>=0)tvDeskTop=v;
		v=CfgInt(s,"gradient_bottom",1);
		if(v>=0)tvDeskBottom=v;
		v=CfgInt(s,"dither",0);
		if((v>=0)&&(v<=2))tvDither=v;
	}
	fclose(f);
}

void PrefsSave()
{
	FILE* f=fopen(CFG_FILE,"wb");
	if(f==0)return;
	char s[200];
	fputs("# sudoku_tui.cfg: the look of sudoku_tui.cpp (Options > Appearance)\n",f);
	snprintf(s,199,"theme = %s\n",TeThNameAt(prefTheme));
	fputs(s,f);
	fputs("# 0 as the theme has it, 1 light, 2 medium, 3 quadrants, 4 checker, 5 braille,\n# 6 vertical stripes, 7 diagonal stripes, 8 gradient of the two colours below\n",f);
	snprintf(s,199,"desktop = %i\n",teDeskPick);
	fputs(s,f);
	snprintf(s,199,"gradient_top = %06x\ngradient_bottom = %06x\n",tvDeskTop&0xFFFFFF,tvDeskBottom&0xFFFFFF);
	fputs(s,f);
	fputs("# the gradient without 24-bit colour: 0 none, 1 error diffusion, 2 ordered\n",f);
	snprintf(s,199,"dither = %i\n",tvDither);
	fputs(s,f);
	fclose(f);
}

// Options > Appearance: the theme, the desktop pattern and its gradient. Both show at
// once; Cancel puts them back.
void RunAppearance()
{
	int win=TvNewCentered(0,"Appearance",48,13,WF_DIALOG);
	if(win<0)return;
	TvAdd(win,C_LABEL,3,2,10,1,"~T~heme",0);
	char names[600];
	TeThemeNames(&names[0],600);
	int th=TvAdd(win,C_COMBO,14,2,30,1,&names[0],CM_THEMEPICK);
	tvCtl[th].val=prefTheme;
	prefsThemeCtl=th;
	TvAdd(win,C_LABEL,3,3,10,1,"~D~esktop",0);
	int dk=TvAdd(win,C_COMBO,14,3,30,1,teDeskNames,CM_DESKPICK);
	tvCtl[dk].val=teDeskPick;
	int oldDesk=teDeskPick;
	int oldTop=tvDeskTop;
	int oldBottom=tvDeskBottom;
	int oldDither=tvDither;
	// the vertical gradient's colours, and how it is dithered without 24-bit colour
	TvAdd(win,C_BUTTON,14,4,15,2,"T~o~p colour",CM_DESKTOPC);
	TvAdd(win,C_BUTTON,30,4,16,2,"Botto~m~ colour",CM_DESKBOTC);
	TvAdd(win,C_LABEL,3,6,10,1,"D~i~ther",0);
	int di=TvAdd(win,C_COMBO,14,6,30,1,teDitherNames,CM_DITHERPICK);
	tvCtl[di].val=tvDither;
	int ok=TvAdd(win,C_BUTTON,10,9,12,2,"O~K~",CM_OK);
	tvCtl[ok].isDefault=1;
	TvAdd(win,C_BUTTON,25,9,12,2,"Cancel",CM_CANCEL);
	tvWin[win].focus=th;
	int res=0;
	while(true)
	{
		res=TvExec(win);
		if(res==CM_DESKTOPC)
		{
			TeShowGradient(dk);
			int c=TeColour("Top colour",tvDeskTop,1);
			if(c>=0)tvDeskTop=c;
		}
		else if(res==CM_DESKBOTC)
		{
			TeShowGradient(dk);
			int c=TeColour("Bottom colour",tvDeskBottom,2);
			if(c>=0)tvDeskBottom=c;
		}
		else break;
	}
	if(res==CM_OK)
	{
		prefTheme=tvCtl[th].val;
		teDeskPick=tvCtl[dk].val;
		PrefsSave();
	}
	else
	{
		teDeskPick=oldDesk;
		tvDeskTop=oldTop;
		tvDeskBottom=oldBottom;
		tvDither=oldDither;
	}
	prefsThemeCtl=-1;
	TvClose(win);
	// the combo box showed each theme as it was picked
	TeUseTheme(prefTheme);
}

void ThemeEditor()
{
	int r=TeRun(prefTheme);
	if(r>=0)
	{
		prefTheme=r;
		PrefsSave();
	}
}

// the theme editor's and colour picker's windows have their own hooks
int IsThemeWin(int win)
{
	int type=tvWin[win].type;
	return (type==W_THEME)||(type==W_COLOUR);
}

void TvAppListItem(int win, int ctl, int i, char* out, int max)
{
	if(tvWin[win].type==W_THEME)TeListItem(ctl,i,out,max);
	else out[0]=0;
}

void TvAppPixels(int id, int* buf, int fullW, int fullH, int ox, int oy, int w, int h)
{
	TePixels(id,buf,fullW,fullH,ox,oy,w,h);
}

void TvAppCommand(int cmd)
{
	tvDirty=1;
	if(cmd==CM_QUIT)tvRunning=0;
	else if(cmd==CM_NEWGAME)NewGame();
	else if(cmd==CM_STATS)ShowStats();
	else if(cmd==CM_UNDO)Undo();
	else if(cmd==CM_NOTES)ToggleNotes();
	else if(cmd==CM_AUTO)
	{
		cpopOpen=0;
		AutoNotes();
	}
	else if(cmd==CM_HELP)ToggleHelp();
	else if(cmd==CM_APPEAR)RunAppearance();
	else if(cmd==CM_THEMEED)ThemeEditor();
}

void TvAppButton(int win, int ctl, int cmd)
{
	if(cmd==CM_THEMEPICK)
	{
		TeUseTheme(tvCtl[ctl].val);
		return;
	}
	if(cmd==CM_DITHERPICK)
	{
		tvDither=tvCtl[ctl].val;
		tvDirty=1;
		return;
	}
	if(cmd==CM_DESKPICK)
	{
		// shown at once, over whichever theme the dialog's combo box has
		teDeskPick=tvCtl[ctl].val;
		if(prefsThemeCtl>=0)TeUseTheme(tvCtl[prefsThemeCtl].val);
		return;
	}
	if((cmd>=CM_TEDEPTH)&&(cmd<=CM_TETHEME))
	{
		TeButton(win,ctl,cmd);
		return;
	}
	TvAppCommand(cmd);
}

void TvAppClosed(int win)
{
	if(win==gameWin)tvRunning=0;
}

int Animating()
{
	float T=Time();
	if((state==ST_SOLVED)&&(T-winT<2.0))return 1;
	if(T-flashT<0.9)return 1;
	if(T-msgT<2.6)return 1;
	return 0;
}

void TvAppTick()
{
	if(ticking)return;
	ticking=1;
	int sec=Elapsed();
	if(sec!=lastSec)
	{
		lastSec=sec;
		tvDirty=1;
	}
	if(Animating())tvDirty=1;
	// the wave runs across the board first, as in sudoku.cpp
	if((state==ST_SOLVED)&&!solvedShown)
		if(Time()-winT>1.2)
		{
			solvedShown=1;
			TvRedraw();
			ShowSolved();
		}
	ticking=0;
}

// ---------------------------------------------------------------- keys and mouse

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

int GameKey(int k)
{
	tvDirty=1;
	if(k==K_ESC)
	{
		if(cpopOpen)cpopOpen=0;
		else sel=-1;
		return 1;     // Esc would close the window
	}
	int target=sel;
	if(cpopOpen)target=cpopCell;
	int shifted=ShiftedDigit(k);
	if((k>='1')&&(k<='9'))
	{
		if(!noteMode)cpopOpen=0;    // the popup stays up for more notes
		Put(target,k-'0');
	}
	else if(shifted>0)Note(target,shifted);
	else if((k=='0')||(k==K_DEL)||(k==K_BACKSPACE)||(k==' ')||(k==8))
	{
		cpopOpen=0;
		Enter(target,0);
	}
	else if((k=='n')||(k=='N'))ToggleNotes();
	else if((k=='u')||(k=='z')||(k=='U')||(k=='Z'))Undo();
	else if((k=='a')||(k=='A'))
	{
		cpopOpen=0;
		AutoNotes();
	}
	else if((k=='h')||(k=='H'))ToggleHelp();
	else if(k==K_ENTER)
	{
		if(cpopOpen)cpopOpen=0;
		else if(sel>=0)
			if(Open(sel))OpenPopup(sel);
	}
	else if(cpopOpen)return 1;
	else if(k==K_UP)Move(0,-1);
	else if(k==K_DOWN)Move(0,1);
	else if(k==K_LEFT)Move(-1,0);
	else if(k==K_RIGHT)Move(1,0);
	else return 0;
	return 1;
}

int TvAppKey(int win, int key)
{
	if(win==gameWin)return GameKey(key);
	if(IsThemeWin(win))return TeKey(win,key);
	return 0;
}

void GameClick(int x, int y, int right)
{
	tvDirty=1;
	if(right&&(x<0))
	{
		// the menu key or Shift+F10: the popup of the selected cell
		if(sel>=0)
			if(Open(sel))OpenPopup(sel);
		return;
	}
	int wasOpen=cpopOpen;
	if(cpopOpen)
	{
		int p=PopupAt(x,y);
		if(p==0)return;
		if(p>0)
		{
			if(p==10)p=0;
			// in notes mode the popup stays up to mark several digits
			if(!noteMode||(p==0))cpopOpen=0;
			if(Enabled(cpopCell,p))Put(cpopCell,p);
			return;
		}
		// a click outside closes the popup and goes on as a normal click
		cpopOpen=0;
	}
	int i=CellAt(x,y);
	if(i>=0)
	{
		int again=(i==sel)&&!wasOpen;
		if(Open(i)&&(right||again))OpenPopup(i);
		else sel=i;
		return;
	}
	int d=PadAt(x,y);
	if(d>0)
	{
		if(d==10)d=0;
		if(sel<0)Message("Select a cell first");
		else Put(sel,d);
		return;
	}
	sel=-1;
}

int TvAppMouse(int win, int ev, int x, int y)
{
	if(IsThemeWin(win))return TeMouse(win,ev,x,y);
	if(win!=gameWin)return 0;
	if(ev==EV_MDOWN)GameClick(x,y,0);
	else if(ev==EV_RDOWN)GameClick(x,y,1);
	else return 0;
	return 1;
}

// ---------------------------------------------------------------- drawing

// the background of cell i
int CellBg(int i, float T)
{
	int bg=BG_CELL0;
	if(((i/9)+(i%9))%2==1)bg=BG_CELL1;
	if(sel>=0)
		if(state!=ST_NONE)
		{
			int sv=cell[sel];
			if(Sees(i,sel))bg=BG_PEER;
			if(sv!=0)
				if(cell[i]==sv)bg=BG_SAME;
			if(i==sel)bg=BG_SEL;
		}
	if(i==flashCell)
		if(T-flashT<0.8)bg=BG_FLASH;
	if(state==ST_SOLVED)
	{
		// a wave of light across the board, corner to corner
		float u=(T-winT)*1.4-((i/9)+(i%9))/16.0;
		if((u>0.15)&&(u<0.85))bg=BG_WAVE;
	}
	return bg;
}

void DrawBoard(int x0, int y0, float T)
{
	// the lines between the boxes
	for(int k=0;k<4;k++)
	{
		int lx=x0+BX+k*(3*CW+1);
		int ly=y0+BY+k*(3*CH+1);
		for(int j=0;j<BOARD_H;j++)TvPut(lx,y0+BY+j,G_VERT,AT_LINES);
		for(int j=0;j<BOARD_W;j++)TvPut(x0+BX+j,ly,G_HORZ,AT_LINES);
	}
	for(int a=0;a<4;a++)
		for(int b=0;b<4;b++)
		{
			int lx=x0+BX+a*(3*CW+1);
			int ly=y0+BY+b*(3*CH+1);
			int ch=0x253C;                 // ┼
			if(b==0)ch=0x252C;             // ┬
			if(b==3)ch=0x2534;             // ┴
			if(a==0)
			{
				ch=0x251C;                 // ├
				if(b==0)ch=G_TL;
				if(b==3)ch=G_BL;
			}
			if(a==3)
			{
				ch=0x2524;                 // ┤
				if(b==0)ch=G_TR;
				if(b==3)ch=G_BR;
			}
			TvPut(lx,ly,ch,AT_LINES);
		}
	int sv=0;
	if(sel>=0)sv=cell[sel];
	for(int i=0;i<81;i++)
	{
		int cx=x0+CellX(i);
		int cy=y0+CellY(i);
		int bg=CellBg(i,T);
		TvFill(cx,cy,CW,CH,' ',bg<<4);
		if(state==ST_NONE)continue;
		int d=cell[i];
		if(d!=0)
		{
			int fg=FG_USER;
			if(given[i])fg=FG_GIVEN;
			if(!Fits(i,d))fg=FG_BAD;     // a clue too, when a wrong digit clashes with it
			BigDigit(d,cx+1,cy,(bg<<4)|fg);
			continue;
		}
		for(int n=1;n<=9;n++)
		{
			if(!(notes[i]&(1<<(n-1))))continue;
			int at=(bg<<4)|FG_NOTE;
			if(n==sv)at=(BG_SAME<<4)|0xF;    // notes of the selected digit stand out
			TvPut(cx+1+((n-1)%3)*2,cy+(n-1)/3,'0'+n,at);
		}
	}
}

void DrawPopup(int x0, int y0)
{
	int at=0x1F;
	if(noteMode)at=0x6F;     // notes mode: the popup marks notes
	TvShadow(x0+cpopX,y0+cpopY,POP_W,POP_H);
	TvFill(x0+cpopX,y0+cpopY,POP_W,POP_H,' ',at);
	TvFrame(x0+cpopX,y0+cpopY,POP_W,POP_H,0,at);
	for(int d=0;d<=9;d++)
	{
		int on=Enabled(cpopCell,d);
		int bat=0x70;
		if(!on)bat=0x78;
		if(d!=0)
		{
			if(cell[cpopCell]==d)bat=(BG_SEL<<4)|0xF;
			if(noteMode)
				if(notes[cpopCell]&(1<<(d-1)))bat=0xE0;
			int bx=x0+PopBX(d);
			int by=y0+PopBY(d);
			TvPut(bx,by,' ',bat);
			TvPut(bx+1,by,'0'+d,bat);
			TvPut(bx+2,by,' ',bat);
		}
		else
		{
			TvFill(x0+cpopX+1,y0+cpopY+4,POP_W-2,1,' ',bat);
			TvText(x0+cpopX+4,y0+cpopY+4,"Clear",bat);
		}
	}
}

void DrawPanel(int x0, int y0, float T)
{
	int x=x0+PX;
	if(state!=ST_NONE)
	{
		for(int k=0;k<NLEVELS;k++)
		{
			int at=0x78;
			if(k<=level)at=0x71;
			TvPut(x+k*2,y0+BY,G_BOX,at);
		}
		char s[16];
		TimeText(Elapsed(),&s[0]);
		int at=AT_TEXT;
		if(state==ST_SOLVED)at=0x71;
		TvText(x+PANEL_W-StrLen(&s[0]),y0+BY,&s[0],at);
		TvText(x,y0+BY+2,levelName[level],AT_DIM);
	}
	// the digits, greyed out where HELP says they cannot go
	for(int d=0;d<=9;d++)
	{
		int on=(state==ST_PLAY);
		if(on)
			if(sel>=0)on=Enabled(sel,d);
		int at=AT_TILE;
		if(!on)at=AT_TILE_OFF;
		if(on&&noteMode&&(d!=0))
			if(sel>=0)
				if(notes[sel]&(1<<(d-1)))at=AT_TILE_NOTE;
		if(d==0)
		{
			TvFill(x,y0+CLEAR_Y,PANEL_W,1,' ',at);
			TvText(x+(PANEL_W-5)/2,y0+CLEAR_Y,"Clear",at);
			continue;
		}
		int tx=x0+TileX(d);
		int ty=y0+TileY(d);
		TvFill(tx,ty,CW,CH,' ',at);
		BigDigit(d,tx+1,ty,at);
		// how many of this digit are still to place
		int left=9-Count(d);
		if((state!=ST_NONE)&&(left>0))
		{
			int lat=AT_TILE_COUNT;
			if(!on)lat=AT_TILE_OFF;
			TvPut(tx+CW-1,ty,'0'+left,(at&0xF0)|(lat&0x0F));
		}
	}
	// the button labels follow the switches
	if(noteMode)StrCpy(&tvCtl[notesBtn].text[0],"~N~otes: on",200);
	else StrCpy(&tvCtl[notesBtn].text[0],"~N~otes: off",200);
	if(help)StrCpy(&tvCtl[helpBtn].text[0],"~H~elp: on",200);
	else StrCpy(&tvCtl[helpBtn].text[0],"~H~elp: off",200);
	// messages, and what the mouse does
	int my=y0+MSG_Y;
	if(T-msgT<2.5)TvText(x,my,&msg[0],AT_MSG);
	else if(state==ST_PLAY)
	{
		if(noteMode)TvText(x,my,"digits mark notes",AT_NOTEHINT);
		else TvText(x,my,"right-click: digit menu",AT_DIM);
	}
	else if(state==ST_NONE)TvText(x,my,"F2 starts a new game",AT_DIM);
	else TvText(x,my,"Solved! F2 for a new game",0x71);
}

void TvAppDraw(int win)
{
	if(tvWin[win].type==W_THEME)TeDraw(win);
	if(tvWin[win].type==W_COLOUR)TeColourDraw(win);
	if(win!=gameWin)return;
	TWin& t=tvWin[win];
	float T=Time();
	DrawBoard(t.x,t.y,T);
	DrawPanel(t.x,t.y,T);
	if(cpopOpen)DrawPopup(t.x,t.y);
}

// ---------------------------------------------------------------- main

int main()
{
	if(!TvStart(CM_QUIT))return 1;
	SudokuInit();
	Load();
	PrefsLoad();
	TeLoadThemes();
	if(prefThemeName[0]!=0)
	{
		prefTheme=TeThFind(&prefThemeName[0]);
		if(prefTheme<0)prefTheme=0;
	}
	TeUseTheme(prefTheme);

	TvMenuAdd("~G~ame");
	TvMenuItem("~N~ew game...","F2",CM_NEWGAME,K_F2);
	TvMenuItem("~S~tatistics","F3",CM_STATS,K_F3);
	TvMenuLine();
	TvMenuItem("~U~ndo","U",CM_UNDO,0);
	TvMenuItem("N~o~tes on/off","N",CM_NOTES,0);
	TvMenuItem("~A~uto notes","A",CM_AUTO,0);
	TvMenuItem("~H~elp on/off","H",CM_HELP,0);
	TvMenuLine();
	TvMenuItem("E~x~it","Alt+X",CM_QUIT,K_ALT+'x');
	TvMenuAdd("~O~ptions");
	TvMenuItem("~A~ppearance...","F9",CM_APPEAR,K_F9);
	TvMenuItem("~T~heme editor...","",CM_THEMEED,0);
	TvStatusAdd("~F2~ New",CM_NEWGAME,0);
	TvStatusAdd("~F3~ Statistics",CM_STATS,0);
	TvStatusAdd("~U~ Undo",CM_UNDO,0);
	TvStatusAdd("~N~ Notes",CM_NOTES,0);
	TvStatusAdd("~A~ Auto notes",CM_AUTO,0);
	TvStatusAdd("~H~ Help",CM_HELP,0);
	TvStatusAdd("~Alt+X~ Exit",CM_QUIT,0);

	int x=(tvW-GAME_W)/2;
	if(x<0)x=0;
	int y=(tvH-GAME_H)/2;
	if(y<1)y=1;
	gameWin=TvNew(W_GAME,"Sudoku",x,y,GAME_W,GAME_H,WF_DIALOG);
	int bx=PX;
	TvAdd(gameWin,C_BUTTON,bx,BTN_Y,BTN_W,2,"~U~ndo",CM_UNDO);
	notesBtn=TvAdd(gameWin,C_BUTTON,bx+BTN_W+1,BTN_Y,BTN_W,2,"~N~otes: off",CM_NOTES);
	TvAdd(gameWin,C_BUTTON,bx,BTN_Y+3,BTN_W,2,"~A~uto notes",CM_AUTO);
	helpBtn=TvAdd(gameWin,C_BUTTON,bx+BTN_W+1,BTN_Y+3,BTN_W,2,"~H~elp: on",CM_HELP);
	TvAdd(gameWin,C_BUTTON,bx,BTN_Y+6,BTN_W,2,"New game",CM_NEWGAME);
	TvAdd(gameWin,C_BUTTON,bx+BTN_W+1,BTN_Y+6,BTN_W,2,"Statistics",CM_STATS);
	tvTickMs=100;

	if(state==ST_NONE)
	{
		TvRedraw();
		NewGame();
	}
	TvRun(-1);
	Save();          // keeps the time played
	TvStop();
	return 0;
}
