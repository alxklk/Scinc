// A small Turbo Vision style text UI: overlapping windows, pull-down menus, a
// status line, modal dialogs and the usual controls, driven by keyboard and mouse.
//
// A program defines the TvApp* functions declared below, builds its menus and
// status line, opens windows and calls TvRun(-1).
//
// Scinc notes: && and || evaluate both sides, so bounds are checked in a separate
// if. Colours are VGA attributes, background<<4 | foreground, as in Turbo Vision.
#ifndef TV_H
#define TV_H

// Scinc looks for #include files from the working directory, so these headers name
// each other as ../tui/x.h, which works both here and from a sibling folder (../t2fc).
#include "../tui/term.h"

// ---------------------------------------------------------------- application hooks

void TvAppDraw(int win);                             // paint the window interior
int  TvAppKey(int win, int key);                     // return 1 if the key was used
int  TvAppMouse(int win, int ev, int x, int y);      // x,y relative to the window
void TvAppCommand(int cmd);                          // menu, status line and hot keys
void TvAppButton(int win, int ctl, int cmd);         // a non-modal window's button, or a
                                                     // slider or combo box that changed
void TvAppClosed(int win);
void TvAppListItem(int win, int ctl, int i, char* out, int max); // items of a virtual list
int  TvAppCanClose(int win);                         // return 0 to keep the window open
int  TvAppPaste(int win, char* s, int n);            // return 1 if the pasted text was used
void TvAppTick();                                    // called every tvTickMs while that is above 0
void TvAppPixels(int id, int* buf, int fullW, int fullH, int ox, int oy, int w, int h);
                                                     // pixels for TvPixels, graphic backends only
int  TvAppStatus(int win);                           // the status line context of the front
                                                     // window (see TvStatusFor)

// ---------------------------------------------------------------- keys and events

#define K_ENTER 13
#define K_TAB 9
#define K_ESC 27
#define K_BACKSPACE 127
#define K_UP 1000
#define K_DOWN 1001
#define K_LEFT 1002
#define K_RIGHT 1003
#define K_HOME 1004
#define K_END 1005
#define K_PGUP 1006
#define K_PGDN 1007
#define K_INS 1008
#define K_DEL 1009
#define K_BTAB 1010
#define K_MENU 1011  // the context menu key
// the keypad's + - * with a modifier held; alone they come as the characters
#define K_KPADD 1012
#define K_KPSUB 1013
#define K_KPMUL 1014
#define K_F1 1101
#define K_F2 1102
#define K_F3 1103
#define K_F4 1104
#define K_F5 1105
#define K_F6 1106
#define K_F7 1107
#define K_F8 1108
#define K_F9 1109
#define K_F10 1110
#define K_F11 1111
#define K_F12 1112
#define K_ALT 2000 // K_ALT+'x'

#define EV_NONE 0
#define EV_KEY 1
#define EV_MDOWN 2
#define EV_MUP 3
#define EV_MDRAG 4
#define EV_WHEEL 5
#define EV_PASTE 6
#define EV_RDOWN 7   // TvAppMouse: a right click, or Shift+F10 with x,y at -1
#define EV_MMOVE 8   // the pointer moved to another cell, no button held (evX, evY);
                     // terminals report it only after TvHover(1)

#define MOD_SHIFT 1
#define MOD_ALT 2
#define MOD_CTRL 4

int evType=0;
int evKey=0;
int evX=0;
int tvHover=0;   // the terminal reports pointer moves (TvHover)
int evY=0;
int evBtn=0;
int evWheel=0;
int evHalf=-1;      // which half of the cell the mouse is in, 0 top, 1 bottom, -1 not known
int evSubX=-1;      // the pixel in the cell the mouse is on, of TvCellPxW by TvCellPxH,
int evSubY=-1;      // in a graphic window; -1 not known
int tvPixDrag=0;    // set while a drag wants every pixel, not only new cells (the
                    // graphic backends clear it when the button comes up)
int evMod=0;        // MOD_* held with a cursor or function key
char evUtf[5];      // the bytes of a non-ASCII character, whose evKey is '?'
int evUtfN=0;

#define TV_PASTEMAX 1000000
char* tvPaste;      // the text of an EV_PASTE, with LF line ends
int tvPasteN=0;
int tvPasteLost=0;  // set if it did not all fit

// ---------------------------------------------------------------- screen

#define TV_MAXW 240
#define TV_MAXH 80
#define TV_CELLS 19200
#define TV_OUTMAX 8192

#define G_DHORZ 0x2550
#define G_DVERT 0x2551
#define G_DTL 0x2554
#define G_DTR 0x2557
#define G_DBL 0x255A
#define G_DBR 0x255D
#define G_HORZ 0x2500
#define G_VERT 0x2502
#define G_TL 0x250C
#define G_TR 0x2510
#define G_BL 0x2514
#define G_BR 0x2518
#define G_DASHH 0x2504   // ┄
#define G_DASHV 0x2506   // ┆
#define G_LIGHT 0x2591
#define G_MEDIUM 0x2592
#define G_QUADS 0x259A     // the upper left and lower right quadrants
#define G_CHECKER 0x1FB95  // checker board fill: the window versions draw it pixel by pixel
#define G_BRAILLE 0x2895   // braille dots 1 3 5 8, a checker of dots
#define G_FULL 0x2588
#define G_LOWHALF 0x2584
#define G_UPHALF 0x2580
#define G_UP 0x25B2
#define G_DOWN 0x25BC
#define G_LEFT 0x25C4
#define G_RIGHT 0x25BA
#define G_BOX 0x25A0
#define G_ZOOM 0x2195
#define G_SUN 0x263C     // a pressed close or zoom box, as in Turbo Vision
#define G_MENU 0x2261
#define G_DOT 0x2022

int tvCh[TV_CELLS];
int tvAt[TV_CELLS];
int tvPrevCh[TV_CELLS];
int tvPrevAt[TV_CELLS];
int tvW=80;
int tvH=25;
int clipX0=0;
int clipY0=0;
int clipX1=80;
int clipY1=25;
int tvCurX=-1;
int tvCurY=-1;
int tvCurShown=0;
int tvCurBig=0;       // the cursor is a block (an editor's overwrite mode); set with tvCurX
int tvCurHide=0;      // the program draws the cursor itself: the terminal's stays at
                      // tvCurX,tvCurY, hidden (for input methods); set with tvCurX
// The screen can underline cells, so that a program may draw its cursors itself as
// underlines (TV_UNDER). Every terminal is taken to, but the Linux console, which
// shows underlined text in another colour instead; TV_UNDERLINE=0 or 1 decides.
int tvUnder=1;
int tvOutUnder=-1;    // the underline the terminal was last told, -1 not known
int tvCurShape=0;     // the shape the terminal was last told: 1 a block, 0 its own
int tvDirty=1;        // the screen needs drawing again
int tvBlinkUsed=0;    // the last redraw drew something that blinks (TvBlinkOn)
int tvBlinkDrawn=0;   // and the phase it drew

int tvLastInput=0;    // term_ms() of the last key, click or paste, for a screen saver

// For drawing something that blinks: 1 while it shows. It shows for 530 ms from the
// last key or click, then is gone as long, and so on; the screen is drawn again when
// that changes.
int TvBlinkPhase()
{
	int t=term_ms()-tvLastInput;
	if(t<0)t=0;
	return 1-(t/530)%2;
}

int TvBlinkOn()
{
	tvBlinkUsed=1;
	tvBlinkDrawn=TvBlinkPhase();
	return tvBlinkDrawn;
}
int tvVga[8];

// Colour themes. A cell keeps its VGA attribute and the theme decides the colours:
// tvFg and tvBg hold 0xFFRRGGBB for the 16 foreground and background indices, kept
// apart because the same index plays different parts, such as black text on grey
// dialogs and the black of shadows. The classic theme sends the terminal's own 16
// colours, the others 24-bit colours, or the nearest of xterm's 256 when COLORTERM does
// not say the terminal has 24-bit colour. The custom theme can use any of the three:
// tvCustDepth says which, and tvCustFg and tvCustBg hold VGA colour numbers (4), xterm
// palette numbers (8) or 0xRRGGBB (24).
#define TH_CLASSIC 0
#define TH_DARK 1
#define TH_MONO 2
#define TH_CUSTOM 3
int tvTheme=0;
int tvDeskCh=G_LIGHT;      // the desktop's pattern, as the theme in use wants it, or
                           // one of the striped ones below
#define TV_DESK_VSTRIPES -1   // columns of light and medium shade by turns
#define TV_DESK_DIAGONAL -2   // diagonal stripes of space, light and medium shade
#define TV_DESK_GRADIENT -3   // tvDeskTop at the top fading to tvDeskBottom (TvDrawGradient)
int tvDeskTop=0x3A6EA5;
int tvDeskBottom=0x0A1A2E;
int tvFg[16];
int tvBg[16];
int tvTrueColor=1;   // the terminal shows 24-bit colours; otherwise themes use xterm's 256
int tvFg256[16];     // the nearest of those 256 to tvFg and tvBg
int tvBg256[16];
int tvDepth=4;       // how the theme sends colours: 4 the terminal's 16, 8 the 256, 24 bits
int tvFgI[16];       // at depth 4 VGA numbers, at depth 8 palette numbers
int tvBgI[16];
int tvBtnShadow=0x70;  // a button's shadow: index 0 or 8, whichever text colour is darker
int tvCustDepth=4;
int tvCustFg[16];
int tvCustBg[16];

// The xterm 256 colour palette entry nearest to 0xRRGGBB: the 6x6x6 cube or the grey ramp.
int TvTo256(int c)
{
	int v[3];
	v[0]=(c>>16)&255;
	v[1]=(c>>8)&255;
	v[2]=c&255;
	int idx=16;
	int dist=0;
	for(int k=0;k<3;k++)
	{
		// the cube levels are 0, 95, 135, 175, 215, 255
		int n=0;
		if(v[k]>=48)n=1;
		if(v[k]>=115)n=(v[k]-35)/40;
		if(n>5)n=5;
		int lv=0;
		if(n>0)lv=55+n*40;
		if(k==0)idx=idx+n*36;
		if(k==1)idx=idx+n*6;
		if(k==2)idx=idx+n;
		dist=dist+(v[k]-lv)*(v[k]-lv);
	}
	int avg=(v[0]+v[1]+v[2])/3;
	int g=(avg-3)/10;
	if(g<0)g=0;
	if(g>23)g=23;
	int gv=8+g*10;
	int gd=0;
	for(int k=0;k<3;k++)
		gd=gd+(v[k]-gv)*(v[k]-gv);
	if(gd<dist)return 232+g;
	return idx;
}

// An attribute with TV_C256 set holds two colours of the xterm 256 colour palette,
// (fg<<8)|bg, which themes leave alone. Pictures use it with half blocks, see TvPix.
#define TV_C256 0x10000
int tvRgb256[256];

// TV_COLORS=16: the terminal is taken to show only its own 16 colours. Everything is
// sent as the nearest of them (taken to be the VGA colours, tvRgb256[0..15]), and the
// desktop gradient is dithered over them.
int tvColors16=0;

// The nearest of the 16 to 0xRRGGBB, in ANSI order (0 black, 1 red ... 15 white).
int TvTo16(int c)
{
	int r=(c>>16)&255;
	int g=(c>>8)&255;
	int b=c&255;
	int best=0;
	int bestD=0x7FFFFFFF;
	for(int i=0;i<16;i++)
	{
		int p=tvRgb256[i];
		int dr=r-((p>>16)&255);
		int dg=g-((p>>8)&255);
		int db=b-(p&255);
		// weighted a little as the eye sees
		int d=dr*dr*3+dg*dg*4+db*db*2;
		if(d<bestD)
		{
			bestD=d;
			best=i;
		}
	}
	return best;
}

// The palette entry to draw 0xRRGGBB with in a cell of TV_C256: of the 16 or the 256.
int TvToPal(int c)
{
	if(tvColors16)return TvTo16(c);
	return TvTo256(c);
}

// An attribute with TV_RGB set holds two colours of 15 bits, 5 per channel,
// (fg<<15)|bg: 32 levels a channel where the 256 palette has 6. Sent as 24-bit colour,
// or as the nearest of the 256 when the terminal has no 24-bit colour. Test it before
// TV_C256, whose bit lies inside the fg here. See TvPixRgb.
#define TV_RGB 0x40000000

// TV_UNDER added to any attribute underlines the cell (the top bit, which no colour
// form uses). Terminals get SGR 4; graphic windows draw a line under the cell.
#define TV_UNDER (1<<31)

// Roles: what the desktop draws with. A role attribute, TV_ROLE|r, takes the colours
// of role r in the current theme. The built-in themes give a role the palette colours
// of its VGA attribute in tvRoleDef; the custom theme sets each one itself. A role
// with a clear background (the syntax colours and line numbers in the custom theme,
// when tvCustRBg is -1) takes the editor's background. Test TV_RGB before TV_ROLE,
// whose bit lies inside the TV_RGB fg, and TV_ROLE before TV_C256.
#define TV_ROLE 0x20000000
#define R_DESK 0
#define R_MENU 1
#define R_MENU_HOT 2
#define R_MENU_SEL 3
#define R_MENU_SELHOT 4
#define R_STATUS 5
#define R_STATUS_HOT 6
#define R_STATUS_SEL 7
#define R_STATUS_SELHOT 8
#define R_SHADOW 9
#define R_WIN 10
#define R_WIN_FRAME 11
#define R_WIN_PASSIVE 12
#define R_WIN_ICON 13
#define R_WIN_PRESSED 14
#define R_DLG 15
#define R_DLG_FRAME 16
#define R_DLG_PASSIVE 17
#define R_DLG_ICON 18
#define R_DLG_PRESSED 19
#define R_HELP 20
#define R_HELP_FRAME 21
#define R_HELP_PASSIVE 22
#define R_HELP_ICON 23
#define R_HELP_PRESSED 24
#define R_LABEL_HOT 25
#define R_BTN 26
#define R_BTN_DEF 27
#define R_BTN_FOCUS 28
#define R_BTN_HOT 29
#define R_BTN_SHADOW 30
#define R_CHECK 31
#define R_CHECK_FOCUS 32
#define R_CHECK_HOT 33
#define R_INPUT 34
#define R_INPUT_ARROW 35
#define R_SLIDER 36
#define R_SLIDER_TRACK 37
#define R_SLIDER_FOCUS 38
#define R_PROGRESS 39
#define R_LIST 40
#define R_LIST_SEL 41
#define R_LIST_FOCUS 42
#define R_SCROLL 43
#define R_COMBO_ARROW 44
#define R_ED_TEXT 45
#define R_ED_KEYWORD 46
#define R_ED_COMMENT 47
#define R_ED_STRING 48
#define R_ED_NUMBER 49
#define R_ED_PREPROC 50
#define R_ED_SYMBOL 51
#define R_ED_LINENO 52
#define R_ED_LINECUR 53
#define R_ED_SELECT 54
#define R_ED_FOUND 55
#define R_ED_MATCH 56
#define R_ED_SCROLL 57
#define R_N 58
#define A_DESK (TV_ROLE|0)
#define A_MENU (TV_ROLE|1)
#define A_MENU_HOT (TV_ROLE|2)
#define A_MENU_SEL (TV_ROLE|3)
#define A_MENU_SELHOT (TV_ROLE|4)
#define A_STATUS (TV_ROLE|5)
#define A_STATUS_HOT (TV_ROLE|6)
#define A_STATUS_SEL (TV_ROLE|7)
#define A_STATUS_SELHOT (TV_ROLE|8)
#define A_SHADOW (TV_ROLE|9)
#define A_WIN (TV_ROLE|10)
#define A_WIN_FRAME (TV_ROLE|11)
#define A_WIN_PASSIVE (TV_ROLE|12)
#define A_WIN_ICON (TV_ROLE|13)
#define A_WIN_PRESSED (TV_ROLE|14)
#define A_DLG (TV_ROLE|15)
#define A_DLG_FRAME (TV_ROLE|16)
#define A_DLG_PASSIVE (TV_ROLE|17)
#define A_DLG_ICON (TV_ROLE|18)
#define A_DLG_PRESSED (TV_ROLE|19)
#define A_HELP (TV_ROLE|20)
#define A_HELP_FRAME (TV_ROLE|21)
#define A_HELP_PASSIVE (TV_ROLE|22)
#define A_HELP_ICON (TV_ROLE|23)
#define A_HELP_PRESSED (TV_ROLE|24)
#define A_LABEL_HOT (TV_ROLE|25)
#define A_BTN (TV_ROLE|26)
#define A_BTN_DEF (TV_ROLE|27)
#define A_BTN_FOCUS (TV_ROLE|28)
#define A_BTN_HOT (TV_ROLE|29)
#define A_BTN_SHADOW (TV_ROLE|30)
#define A_CHECK (TV_ROLE|31)
#define A_CHECK_FOCUS (TV_ROLE|32)
#define A_CHECK_HOT (TV_ROLE|33)
#define A_INPUT (TV_ROLE|34)
#define A_INPUT_ARROW (TV_ROLE|35)
#define A_SLIDER (TV_ROLE|36)
#define A_SLIDER_TRACK (TV_ROLE|37)
#define A_SLIDER_FOCUS (TV_ROLE|38)
#define A_PROGRESS (TV_ROLE|39)
#define A_LIST (TV_ROLE|40)
#define A_LIST_SEL (TV_ROLE|41)
#define A_LIST_FOCUS (TV_ROLE|42)
#define A_SCROLL (TV_ROLE|43)
#define A_COMBO_ARROW (TV_ROLE|44)
#define A_ED_TEXT (TV_ROLE|45)
#define A_ED_KEYWORD (TV_ROLE|46)
#define A_ED_COMMENT (TV_ROLE|47)
#define A_ED_STRING (TV_ROLE|48)
#define A_ED_NUMBER (TV_ROLE|49)
#define A_ED_PREPROC (TV_ROLE|50)
#define A_ED_SYMBOL (TV_ROLE|51)
#define A_ED_LINENO (TV_ROLE|52)
#define A_ED_LINECUR (TV_ROLE|53)
#define A_ED_SELECT (TV_ROLE|54)
#define A_ED_FOUND (TV_ROLE|55)
#define A_ED_MATCH (TV_ROLE|56)
#define A_ED_SCROLL (TV_ROLE|57)
int tvRoleDef[58]={0x71,0x70,0x74,0x20,0x24,0x70,0x74,0x20,0x24,0x08,0x1E,0x1F,0x17,0x1A,0x1E,0x70,0x7F,0x78,0x7A,0x7E,0x30,0x3F,0x37,0x3A,0x3E,0x7E,0x20,0x2B,0x2F,0x2E,0x70,0x30,0x3F,0x3E,0x1F,0x1A,0x79,0x78,0x74,0x1F,0x30,0x3E,0x2F,0x31,0x20,0x1E,0x1F,0x17,0x1B,0x1D,0x1A,0x1C,0x17,0x1E,0x30,0x4F,0x2F,0x13};
// Roles from R_N on are the desktop gradient's rows (R_GRAD+row, TvDrawGradient),
// a colour for each half of the row, then the same rows darker under a window's
// shadow (R_GRAD+TV_MAXH+row); the arrays have room for TV_MAXH of each.
#define R_GRAD 58
int tvRFgI[218];     // the role colours as tvFgI and tvBgI hold them for the depth
int tvRBgI[218];
int tvRFg[218];      // 0xFFRRGGBB
int tvRBg[218];
int tvRFg256[218];
int tvRBg256[218];
int tvCustRFg[58];   // the custom theme's roles, as tvCustFg; -1 a clear background
int tvCustRBg[58];

// A role whose background can be clear: the editor's syntax colours and line numbers.
int TvRoleClear(int r)
{
	return ((r>=R_ED_KEYWORD)&&(r<=R_ED_LINECUR));
}

// 0xRRGGBB to 15 bits and back (to 0xFFRRGGBB).
int TvTo15(int c)
{
	return (((c>>19)&31)<<10)|(((c>>11)&31)<<5)|((c>>3)&31);
}

int TvFrom15(int v)
{
	int r=(v>>10)&31;
	int g=(v>>5)&31;
	int b=v&31;
	r=(r<<3)|(r>>2);
	g=(g<<3)|(g>>2);
	b=(b<<3)|(b>>2);
	return 0xFF000000|(r<<16)|(g<<8)|b;
}

// Colour c (0xRRGGBB) darkened, as under a window's shadow.
int TvShade(int c)
{
	int r=((c>>16)&255)*2/5;
	int g=((c>>8)&255)*2/5;
	int b=(c&255)*2/5;
	return (r<<16)|(g<<8)|b;
}

// The 0xFFRRGGBB colours of a cell attribute.
int TvAtFg(int at)
{
	if(at&TV_RGB)return TvFrom15((at>>15)&32767);
	if(at&TV_ROLE)return tvRFg[at&255];
	if(at&TV_C256)return tvRgb256[(at>>8)&255];
	return tvFg[at&15];
}

int TvAtBg(int at)
{
	if(at&TV_RGB)return TvFrom15(at&32767);
	if(at&TV_ROLE)return tvRBg[at&255];
	if(at&TV_C256)return tvRgb256[at&255];
	return tvBg[(at>>4)&15];
}

// Reads 16 colours written as six hex digits each, separated by spaces.
void TvParsePal(int* dst, char* s)
{
	int i=0;
	for(int k=0;k<16;k++)
	{
		while(s[i]==' ')i++;
		int v=0;
		for(int d=0;d<6;d++)
		{
			int c=s[i];
			int n=c-'0';
			if(c>='a')n=c-'a'+10;
			v=v*16+n;
			i++;
		}
		dst[k]=0xFF000000|v;
	}
}

// The VGA colours in their own order: blue is 1, red 4.
char* tvVgaHex="000000 0000aa 00aa00 00aaaa aa0000 aa00aa aa5500 aaaaaa 555555 5555ff 55ff55 55ffff ff5555 ff55ff ffff55 ffffff";

// Rec. 601 brightness of 0xRRGGBB, 0..255.
int TvLuma(int c)
{
	return (((c>>16)&255)*299+((c>>8)&255)*587+(c&255)*114)/1000;
}

// The 0xFFRRGGBB of a custom theme value at depth d.
int TvCustRgb(int d, int v)
{
	if(d==4)
	{
		int vga[16];
		TvParsePal(&vga[0],tvVgaHex);
		return vga[v&15];
	}
	if(d==8)return tvRgb256[v&255];
	return 0xFF000000|v;
}

void TvSetTheme(int n)
{
	char* vga=tvVgaHex;
	tvTheme=n;
	tvDepth=24;
	for(int i=0;i<16;i++)
	{
		tvFgI[i]=i;
		tvBgI[i]=i;
	}
	if(n==TH_CUSTOM)
	{
		tvDepth=tvCustDepth;
		for(int i=0;i<16;i++)
		{
			tvFgI[i]=tvCustFg[i];
			tvBgI[i]=tvCustBg[i];
			tvFg[i]=TvCustRgb(tvDepth,tvCustFg[i]);
			tvBg[i]=TvCustRgb(tvDepth,tvCustBg[i]);
		}
	}
	else if(n==TH_DARK)
	{
		TvParsePal(&tvFg[0],"d4d4d4 4a4a50 6a9955 4ec9b0 f47067 c586c0 d7ba7d 9a9a9a 18181a 569cd6 89d185 9cdcfe f48771 d7a0f0 e8dfa8 ffffff");
		TvParsePal(&tvBg[0],"0c0c0c 1e1e1e 2e6b40 264f78 6b2020 5a2a5a 6b5a1e 333337 252526 3a5a9a 3c8a50 3a8a9a a04040 a050a0 a09030 d0d0d0");
	}
	else if(n==TH_MONO)
	{
		TvParsePal(&tvFg[0],"000000 8a8a8a b0b0b0 b0b0b0 ffffff b0b0b0 b0b0b0 a8a8a8 606060 d8d8d8 d8d8d8 d8d8d8 d8d8d8 d8d8d8 e0e0e0 ffffff");
		TvParsePal(&tvBg[0],"000000 141414 505050 838383 303030 303030 303030 a4a4a4 000000 909090 909090 909090 909090 909090 a0a0a0 e0e0e0");
	}
	else
	{
		tvTheme=TH_CLASSIC;
		tvDepth=4;
		TvParsePal(&tvFg[0],vga);
		TvParsePal(&tvBg[0],vga);
	}
	for(int i=0;i<16;i++)
	{
		tvFg256[i]=TvTo256(tvFg[i]);
		tvBg256[i]=TvTo256(tvBg[i]);
	}
	tvBtnShadow=0x70;
	if(TvLuma(tvFg[8])<TvLuma(tvFg[0]))tvBtnShadow=0x78;
	for(int r=0;r<R_N;r++)
	{
		int def=tvRoleDef[r];
		if(r==R_BTN_SHADOW)def=tvBtnShadow;
		int fg=def&15;
		int bg=(def>>4)&15;
		int clear=TvRoleClear(r);
		if(n==TH_CUSTOM)
		{
			tvRFgI[r]=tvCustRFg[r];
			tvRFg[r]=TvCustRgb(tvDepth,tvCustRFg[r]);
			clear=(tvCustRBg[r]<0);
			if(!clear)
			{
				tvRBgI[r]=tvCustRBg[r];
				tvRBg[r]=TvCustRgb(tvDepth,tvCustRBg[r]);
			}
		}
		else
		{
			tvRFgI[r]=tvFgI[fg];
			tvRFg[r]=tvFg[fg];
			tvRBgI[r]=tvBgI[bg];
			tvRBg[r]=tvBg[bg];
		}
		// R_ED_TEXT comes before the roles that can be clear
		if(clear&&(r!=R_ED_TEXT))
		{
			tvRBgI[r]=tvRBgI[R_ED_TEXT];
			tvRBg[r]=tvRBg[R_ED_TEXT];
		}
		tvRFg256[r]=TvTo256(tvRFg[r]);
		tvRBg256[r]=TvTo256(tvRBg[r]);
	}
	// the cells keep their attributes, so all of them are sent again
	for(int i=0;i<TV_CELLS;i++)
		tvPrevCh[i]=-1;
	tvDirty=1;
}

char tvOut[TV_OUTMAX];
int tvOutN=0;

void OutFlush()
{
	tvOut[tvOutN]=0;
	fputs(&tvOut[0],stdout);
	fflush(stdout);
	tvOutN=0;
}

void OutByte(int c)
{
	tvOut[tvOutN]=c;
	tvOutN++;
	if(tvOutN>=TV_OUTMAX-1)
		OutFlush();
}

void OutStr(char* s)
{
	int i=0;
	while(s[i]!=0)
	{
		OutByte(s[i]);
		i++;
	}
}

void OutInt(int n)
{
	if(n>=100)OutByte('0'+n/100);
	if(n>=10)OutByte('0'+n/10%10);
	OutByte('0'+n%10);
}

void OutUtf8(int c)
{
	if(c<0x80)
		OutByte(c);
	else if(c<0x800)
	{
		OutByte(0xC0|(c>>6));
		OutByte(0x80|(c&63));
	}
	else if(c<0x10000)
	{
		OutByte(0xE0|(c>>12));
		OutByte(0x80|((c>>6)&63));
		OutByte(0x80|(c&63));
	}
	else
	{
		OutByte(0xF0|(c>>18));
		OutByte(0x80|((c>>12)&63));
		OutByte(0x80|((c>>6)&63));
		OutByte(0x80|(c&63));
	}
}

void OutMove(int x, int y)
{
	OutByte(27);
	OutByte('[');
	OutInt(y+1);
	OutByte(';');
	OutInt(x+1);
	OutByte('H');
}

// The first 16 are the VGA colours in ANSI order, as the graphic backend shows them.
void TvInitRgb256()
{
	int vga[16];
	TvParsePal(&vga[0],"000000 aa0000 00aa00 aa5500 0000aa aa00aa 00aaaa aaaaaa 555555 ff5555 55ff55 ffff55 5555ff ff55ff 55ffff ffffff");
	for(int i=0;i<16;i++)
		tvRgb256[i]=vga[i];
	for(int i=0;i<216;i++)
	{
		int r=i/36;
		int g=i/6%6;
		int b=i%6;
		if(r>0)r=55+r*40;
		if(g>0)g=55+g*40;
		if(b>0)b=55+b*40;
		tvRgb256[16+i]=0xFF000000|(r<<16)|(g<<8)|b;
	}
	for(int i=0;i<24;i++)
	{
		int v=8+i*10;
		tvRgb256[232+i]=0xFF000000|(v<<16)|(v<<8)|v;
	}
}

void OutRgb(int c)
{
	OutInt((c>>16)&255);
	OutByte(';');
	OutInt((c>>8)&255);
	OutByte(';');
	OutInt(c&255);
}

// Two of the terminal's 16 colours, in ANSI order.
void OutAnsi16(int fg, int bg)
{
	int f=30+fg;
	if(fg>7)f=90+fg-8;
	int b=40+bg;
	if(bg>7)b=100+bg-8;
	OutByte(27);
	OutByte('[');
	OutInt(f);
	OutByte(';');
	OutInt(b);
	OutByte('m');
}

void OutAttrColors(int at);

void OutAttr(int at)
{
	int u=0;
	if(at&TV_UNDER)u=1;
	if(u!=tvOutUnder)
	{
		if(u)OutStr("\x1b[4m");
		else OutStr("\x1b[24m");
		tvOutUnder=u;
	}
	OutAttrColors(at&0x7FFFFFFF);
}

void OutAttrColors(int at)
{
	if(tvColors16)
	{
		// colours of their own go to the nearest of the 16; theme colours below,
		// where 4-bit themes send their own
		if(at&TV_RGB)
		{
			OutAnsi16(TvTo16(TvAtFg(at)),TvTo16(TvAtBg(at)));
			return;
		}
		if((at&TV_ROLE)&&((at&255)>=R_GRAD))
		{
			OutAnsi16(TvTo16(tvRFg[at&255]),TvTo16(tvRBg[at&255]));
			return;
		}
		if(!(at&TV_ROLE)&&(at&TV_C256))
		{
			int f=(at>>8)&255;
			int b=at&255;
			if(f>15)f=TvTo16(tvRgb256[f]);
			if(b>15)b=TvTo16(tvRgb256[b]);
			OutAnsi16(f,b);
			return;
		}
	}
	if(at&TV_RGB)
	{
		int f=TvAtFg(at);
		int b=TvAtBg(at);
		if(tvTrueColor)
		{
			OutStr("\x1b[38;2;");
			OutRgb(f);
			OutStr(";48;2;");
			OutRgb(b);
		}
		else
		{
			OutStr("\x1b[38;5;");
			OutInt(TvTo256(f));
			OutStr(";48;5;");
			OutInt(TvTo256(b));
		}
		OutByte('m');
		return;
	}
	int fgI=0;
	int bgI=0;
	int fgC=0;
	int bgC=0;
	int fg256=0;
	int bg256=0;
	if((at&TV_ROLE)&&((at&255)>=R_GRAD))
	{
		// a gradient row: 24-bit whatever the theme's depth
		int r=at&255;
		if(tvTrueColor)
		{
			OutStr("\x1b[38;2;");
			OutRgb(tvRFg[r]);
			OutStr(";48;2;");
			OutRgb(tvRBg[r]);
		}
		else
		{
			OutStr("\x1b[38;5;");
			OutInt(tvRFg256[r]);
			OutStr(";48;5;");
			OutInt(tvRBg256[r]);
		}
		OutByte('m');
		return;
	}
	if(at&TV_ROLE)
	{
		int r=at&255;
		fgI=tvRFgI[r];
		bgI=tvRBgI[r];
		fgC=tvRFg[r];
		bgC=tvRBg[r];
		fg256=tvRFg256[r];
		bg256=tvRBg256[r];
	}
	else if(at&TV_C256)
	{
		OutStr("\x1b[38;5;");
		OutInt((at>>8)&255);
		OutStr(";48;5;");
		OutInt(at&255);
		OutByte('m');
		return;
	}
	else
	{
		int fi=at&15;
		int bi=(at>>4)&15;
		fgI=tvFgI[fi];
		bgI=tvBgI[bi];
		fgC=tvFg[fi];
		bgC=tvBg[bi];
		fg256=tvFg256[fi];
		bg256=tvBg256[bi];
	}
	if(tvColors16&&(tvDepth!=4))
	{
		OutAnsi16(TvTo16(fgC),TvTo16(bgC));
		return;
	}
	if(tvDepth==8)
	{
		OutStr("\x1b[38;5;");
		OutInt(fgI&255);
		OutStr(";48;5;");
		OutInt(bgI&255);
		OutByte('m');
		return;
	}
	if((tvDepth==24)&&!tvTrueColor)
	{
		OutStr("\x1b[38;5;");
		OutInt(fg256);
		OutStr(";48;5;");
		OutInt(bg256);
		OutByte('m');
		return;
	}
	if(tvDepth==24)
	{
		OutStr("\x1b[38;2;");
		OutRgb(fgC);
		OutStr(";48;2;");
		OutRgb(bgC);
		OutByte('m');
		return;
	}
	int fg=fgI&15;
	int bg=bgI&15;
	int f=tvVga[fg&7]+30;
	if(fg>7)f=f+60;
	int b=tvVga[bg&7]+40;
	if(bg>7)b=b+60;
	OutByte(27);
	OutByte('[');
	OutInt(f);
	OutByte(';');
	OutInt(b);
	OutByte('m');
}

#ifdef TV_GFX
void GfxFlush();
#endif

// Sends only the cells that changed since the last call.
void TvFlush()
{
#ifdef TV_GFX
	// a block cursor is its cell in the colours the other way round
	if(tvCurBig&&(tvCurX>=0))
	{
		int i=tvCurY*TV_MAXW+tvCurX;
		int at=tvAt[i];
		tvAt[i]=TV_RGB|(TvTo15(TvAtBg(at))<<15)|TvTo15(TvAtFg(at));
	}
	GfxFlush();
	return;
#endif
	int curAt=-1;
	tvOutUnder=-1;   // whatever came between flushes (a reset), SGR 4 or 24 goes first
	int penX=-1;
	int penY=-1;
	for(int y=0;y<tvH;y++)
	{
		int row=y*TV_MAXW;
		for(int x=0;x<tvW;x++)
		{
			int i=row+x;
			int ch=tvCh[i];
			int at=tvAt[i];
			if((ch!=tvPrevCh[i])||(at!=tvPrevAt[i]))
			{
				tvPrevCh[i]=ch;
				tvPrevAt[i]=at;
				if((x!=penX)||(y!=penY))
					OutMove(x,y);
				if(at!=curAt)
				{
					OutAttr(at);
					curAt=at;
				}
				OutUtf8(ch);
				penX=x+1;
				penY=y;
			}
		}
	}
	if((tvCurX>=0)&&tvCurHide)
	{
		OutMove(tvCurX,tvCurY);
		if(tvCurShown)OutStr("\x1b[?25l");
		tvCurShown=0;
	}
	else if(tvCurX>=0)
	{
		OutMove(tvCurX,tvCurY);
		if(!tvCurShown)OutStr("\x1b[?25h");
		tvCurShown=1;
		// a blinking block, or back to the terminal's own (DECSCUSR; terminals that
		// do not know it leave the cursor as it is)
		if(tvCurBig!=tvCurShape)
		{
			if(tvCurBig)OutStr("\x1b[1 q");
			else OutStr("\x1b[0 q");
			tvCurShape=tvCurBig;
		}
	}
	else
	{
		if(tvCurShown)OutStr("\x1b[?25l");
		tvCurShown=0;
	}
	OutFlush();
}

void TvClip(int x0, int y0, int x1, int y1)
{
	clipX0=x0;
	clipY0=y0;
	clipX1=x1;
	clipY1=y1;
	if(clipX0<0)clipX0=0;
	if(clipY0<0)clipY0=0;
	if(clipX1>tvW)clipX1=tvW;
	if(clipY1>tvH)clipY1=tvH;
}

void TvPut(int x, int y, int ch, int at)
{
	if((x<clipX0)||(x>=clipX1)||(y<clipY0)||(y>=clipY1))
		return;
	int i=y*TV_MAXW+x;
	tvCh[i]=ch;
	tvAt[i]=at;
}

void TvFill(int x, int y, int w, int h, int ch, int at)
{
	// clipped once, then straight into the cells
	int x0=(x<clipX0)?clipX0:x;
	int y0=(y<clipY0)?clipY0:y;
	int x1=(x+w>clipX1)?clipX1:x+w;
	int y1=(y+h>clipY1)?clipY1:y+h;
	for(int j=y0;j<y1;j++)
	{
		int row=j*TV_MAXW;
		for(int i=row+x0;i<row+x1;i++)
		{
			tvCh[i]=ch;
			tvAt[i]=at;
		}
	}
}

// Two square pixels in one cell, top and bottom, as xterm 256 colours.
void TvPix(int x, int y, int top, int bottom)
{
	if(top==bottom)TvPut(x,y,' ',TV_C256|bottom);
	else TvPut(x,y,G_UPHALF,TV_C256|(top<<8)|bottom);
}

// Two square pixels in one cell, top and bottom, as 0xRRGGBB (kept to 5 bits a
// channel, see TV_RGB).
void TvPixRgb(int x, int y, int top, int bottom)
{
	int t=TvTo15(top);
	int b=TvTo15(bottom);
	if(t==b)TvPut(x,y,' ',TV_RGB|(b<<15)|b);
	else TvPut(x,y,G_UPHALF,TV_RGB|(t<<15)|b);
}

// ---------------------------------------------------------------- pixel pictures

// The graphic backends can show real pixels in place of cells: TvPixels marks a
// rectangle of cells, and when the screen is flushed the backend asks the program
// for the pixels there with TvAppPixels: fullW*fullH pixels for the whole rectangle,
// of which it wants the w*h at ox,oy (the part inside the clip), as 0xAARRGGBB.
// Whatever is drawn over those cells afterwards (a window in front, a menu) shows
// instead, as any cell would. A terminal has no pixels: TvPixels does nothing there
// and TvHasPixels says 0, so a program draws half blocks instead (TvPixRgb). With
// tvCellPics set a graphic program does the same.
// key tells whether the picture changed: the same id, place and key as in the
// last flush means the pixels need not be asked for again.
#define TV_PIXCH 0x10FFFE      // the character of a cell showing pixels
#define TV_PIXAT 0x0F000000    // | id, its attribute
#define TV_MAXPIX 16
int tvPixN=0;
int tvPixId[TV_MAXPIX];
int tvPixR[TV_MAXPIX*9];       // x, y, w, h, the visible x0, y0, x1, y1, key
int tvPixPrevN=-1;
int tvPixPrev[TV_MAXPIX*10];
int tvPixPrevCW=0;
int tvPixPrevCH=0;

// A graphic program can still ask for half blocks, as in a terminal.
int tvCellPics=0;

int TvHasPixels()
{
#ifdef TV_GFX
	return !tvCellPics;
#endif
	return 0;
}

int GfxCellPxW();
int GfxCellPxH();

// The pixels in a cell: the backend's, or the two half blocks of a terminal.
int TvCellPxW()
{
#ifdef TV_GFX
	if(!tvCellPics)return GfxCellPxW();
#endif
	return 1;
}

int TvCellPxH()
{
#ifdef TV_GFX
	if(!tvCellPics)return GfxCellPxH();
#endif
	return 2;
}

void TvPixels(int id, int x, int y, int w, int h, int key)
{
	if(!TvHasPixels())return;
	if(tvPixN>=TV_MAXPIX)return;
	int x0=x;
	int y0=y;
	int x1=x+w;
	int y1=y+h;
	if(x0<clipX0)x0=clipX0;
	if(y0<clipY0)y0=clipY0;
	if(x1>clipX1)x1=clipX1;
	if(y1>clipY1)y1=clipY1;
	if((x1<=x0)||(y1<=y0))return;
	for(int j=y0;j<y1;j++)
		for(int i=x0;i<x1;i++)
		{
			tvCh[j*TV_MAXW+i]=TV_PIXCH;
			tvAt[j*TV_MAXW+i]=TV_PIXAT|id;
		}
	int* r=&tvPixR[tvPixN*9];
	tvPixId[tvPixN]=id;
	r[0]=x;
	r[1]=y;
	r[2]=w;
	r[3]=h;
	r[4]=x0;
	r[5]=y0;
	r[6]=x1;
	r[7]=y1;
	r[8]=key;
	tvPixN++;
}

// 1 if a cell shows pixels (a shadow over it does not).
int TvIsPixCell(int ch, int at)
{
	if(ch!=TV_PIXCH)return 0;
	if((at&0x7F000000)!=TV_PIXAT)return 0;
	return 1;
}

// Have the pictures changed since the last flush (TvPixCommit)?
int TvPixChanged()
{
	if(tvPixN!=tvPixPrevN)return 1;
	if((TvCellPxW()!=tvPixPrevCW)||(TvCellPxH()!=tvPixPrevCH))return 1;
	for(int k=0;k<tvPixN;k++)
	{
		if(tvPixPrev[k*10]!=tvPixId[k])return 1;
		for(int j=0;j<9;j++)
			if(tvPixPrev[k*10+1+j]!=tvPixR[k*9+j])return 1;
	}
	return 0;
}

void TvPixCommit()
{
	tvPixPrevN=tvPixN;
	tvPixPrevCW=TvCellPxW();
	tvPixPrevCH=TvCellPxH();
	for(int k=0;k<tvPixN;k++)
	{
		tvPixPrev[k*10]=tvPixId[k];
		for(int j=0;j<9;j++)
			tvPixPrev[k*10+1+j]=tvPixR[k*9+j];
	}
}

int StrLen(char* s)
{
	int n=0;
	while(s[n]!=0)n++;
	return n;
}

void StrCpy(char* d, char* s, int max)
{
	int i=0;
	while(i<max-1)
	{
		if(s[i]==0)break;
		d[i]=s[i];
		i++;
	}
	d[i]=0;
}

// Decodes one UTF-8 code point at s[i] and moves i past it. Invalid bytes give '?'.
int TvUtf8One(char* s, int& i)
{
	int c=(unsigned char)s[i];
	i++;
	if(c<0x80)return c;
	int more=0;
	int v=0;
	if((c>=0xC2)&&(c<0xE0))
	{
		more=1;
		v=c&31;
	}
	else if((c>=0xE0)&&(c<0xF0))
	{
		more=2;
		v=c&15;
	}
	else if((c>=0xF0)&&(c<0xF5))
	{
		more=3;
		v=c&7;
	}
	else return '?';
	for(int k=0;k<more;k++)
	{
		int n=s[i];
		if((n&0xC0)!=0x80)return '?';
		v=(v<<6)|(n&63);
		i++;
	}
	// beyond the three-byte range only Symbols for Legacy Computing, which are one
	// column wide; emoji and the like take two and would shift the rest of the line
	if((v>0xFFFF)&&((v<0x1FB00)||(v>0x1FBFF)))return '?';
	return v;
}

// Letters followed by a combining mark (U+0300..U+036F), as some systems write
// names (macOS, files from the web: "і" and U+0308 for "ї"), and the one character
// Unicode composes them into: tvCmpKey is base<<7 | (mark-0x300), sorted, tvCmpVal
// the composed character. Made with Python's unicodedata (NFC); TvUtf8 uses it.
#define TV_CMP_N 1131

int tvCmpKey[TV_CMP_N]={
	0x2080,0x2081,0x2082,0x2083,0x2084,0x2086,0x2087,0x2088,0x2089,0x208A,0x208C,0x208F,
	0x2091,0x20A3,0x20A5,0x20A8,0x20C0,0x20C1,0x2107,0x2123,0x2131,0x2181,0x2182,0x2187,
	0x218C,0x21A7,0x21C1,0x2207,0x220C,0x2223,0x2227,0x222D,0x2231,0x2280,0x2281,0x2282,
	0x2283,0x2284,0x2286,0x2287,0x2288,0x2289,0x228C,0x228F,0x2291,0x22A3,0x22A7,0x22A8,
	0x22AD,0x22B0,0x22C0,0x22C1,0x2307,0x2381,0x2382,0x2384,0x2386,0x2387,0x238C,0x23A7,
	0x23C1,0x2402,0x2407,0x2408,0x240C,0x2423,0x2427,0x242E,0x2480,0x2481,0x2482,0x2483,
	0x2484,0x2486,0x2487,0x2488,0x2489,0x248C,0x248F,0x2491,0x24A3,0x24A8,0x24B0,0x24C0,
	0x24C1,0x24C4,0x2502,0x2581,0x258C,0x25A3,0x25A7,0x25B1,0x25C1,0x2601,0x260C,0x2623,
	0x2627,0x262D,0x2631,0x2641,0x2681,0x2687,0x26A3,0x26C1,0x2700,0x2701,0x2703,0x2707,
	0x270C,0x2723,0x2727,0x272D,0x2731,0x2740,0x2741,0x2780,0x2781,0x2782,0x2783,0x2784,
	0x2786,0x2787,0x2788,0x2789,0x278B,0x278C,0x278F,0x2791,0x279B,0x27A3,0x27A8,0x27C0,
	0x27C1,0x2801,0x2807,0x2841,0x2901,0x2907,0x290C,0x290F,0x2911,0x2923,0x2927,0x2931,
	0x2941,0x2981,0x2982,0x2987,0x298C,0x29A3,0x29A6,0x29A7,0x29C1,0x2A07,0x2A0C,0x2A23,
	0x2A26,0x2A27,0x2A2D,0x2A31,0x2A80,0x2A81,0x2A82,0x2A83,0x2A84,0x2A86,0x2A88,0x2A89,
	0x2A8A,0x2A8B,0x2A8C,0x2A8F,0x2A91,0x2A9B,0x2AA3,0x2AA4,0x2AA8,0x2AAD,0x2AB0,0x2AC0,
	0x2AC1,0x2AC4,0x2B03,0x2B23,0x2B80,0x2B81,0x2B82,0x2B87,0x2B88,0x2BA3,0x2BC0,0x2BC1,
	0x2C07,0x2C08,0x2C80,0x2C81,0x2C82,0x2C83,0x2C84,0x2C87,0x2C88,0x2C89,0x2CA3,0x2CC0,
	0x2CC1,0x2D01,0x2D02,0x2D07,0x2D0C,0x2D23,0x2D31,0x2D41,0x3080,0x3081,0x3082,0x3083,
	0x3084,0x3086,0x3087,0x3088,0x3089,0x308A,0x308C,0x308F,0x3091,0x30A3,0x30A5,0x30A8,
	0x30C0,0x30C1,0x3107,0x3123,0x3131,0x3181,0x3182,0x3187,0x318C,0x31A7,0x31C1,0x3207,
	0x320C,0x3223,0x3227,0x322D,0x3231,0x3280,0x3281,0x3282,0x3283,0x3284,0x3286,0x3287,
	0x3288,0x3289,0x328C,0x328F,0x3291,0x32A3,0x32A7,0x32A8,0x32AD,0x32B0,0x32C0,0x32C1,
	0x3307,0x3381,0x3382,0x3384,0x3386,0x3387,0x338C,0x33A7,0x33C1,0x3402,0x3407,0x3408,
	0x340C,0x3423,0x3427,0x342E,0x3431,0x3480,0x3481,0x3482,0x3483,0x3484,0x3486,0x3488,
	0x3489,0x348C,0x348F,0x3491,0x34A3,0x34A8,0x34B0,0x34C0,0x34C1,0x34C4,0x3502,0x350C,
	0x3581,0x358C,0x35A3,0x35A7,0x35B1,0x35C1,0x3601,0x360C,0x3623,0x3627,0x362D,0x3631,
	0x3641,0x3681,0x3687,0x36A3,0x36C1,0x3700,0x3701,0x3703,0x3707,0x370C,0x3723,0x3727,
	0x372D,0x3731,0x3740,0x3741,0x3780,0x3781,0x3782,0x3783,0x3784,0x3786,0x3787,0x3788,
	0x3789,0x378B,0x378C,0x378F,0x3791,0x379B,0x37A3,0x37A8,0x37C0,0x37C1,0x3801,0x3807,
	0x3841,0x3901,0x3907,0x390C,0x390F,0x3911,0x3923,0x3927,0x3931,0x3941,0x3981,0x3982,
	0x3987,0x398C,0x39A3,0x39A6,0x39A7,0x39C1,0x3A07,0x3A08,0x3A0C,0x3A23,0x3A26,0x3A27,
	0x3A2D,0x3A31,0x3A80,0x3A81,0x3A82,0x3A83,0x3A84,0x3A86,0x3A88,0x3A89,0x3A8A,0x3A8B,
	0x3A8C,0x3A8F,0x3A91,0x3A9B,0x3AA3,0x3AA4,0x3AA8,0x3AAD,0x3AB0,0x3AC0,0x3AC1,0x3AC4,
	0x3B03,0x3B23,0x3B80,0x3B81,0x3B82,0x3B87,0x3B88,0x3B8A,0x3BA3,0x3BC0,0x3BC1,0x3C07,
	0x3C08,0x3C80,0x3C81,0x3C82,0x3C83,0x3C84,0x3C87,0x3C88,0x3C89,0x3C8A,0x3CA3,0x3CC0,
	0x3CC1,0x3D01,0x3D02,0x3D07,0x3D0C,0x3D23,0x3D31,0x3D41,0x6100,0x6101,0x6103,0x6109,
	0x6123,0x6140,0x6141,0x6204,0x6281,0x62C1,0x6301,0x6304,0x6341,0x6381,0x63C1,0x6500,
	0x6501,0x6503,0x6509,0x6523,0x6540,0x6541,0x6781,0x67C1,0x691B,0x699B,0x6A00,0x6A01,
	0x6A03,0x6A09,0x6A23,0x6A40,0x6A41,0x6A81,0x6A84,0x6A88,0x6A9B,0x6AC1,0x6B04,0x6C01,
	0x6C41,0x6C9B,0x6D1B,0x6E00,0x6E01,0x6E04,0x6E0C,0x6E40,0x6E41,0x7100,0x7101,0x7103,
	0x7109,0x7123,0x7140,0x7141,0x7204,0x7281,0x72C1,0x7301,0x7304,0x7341,0x7381,0x73C1,
	0x7500,0x7501,0x7503,0x7509,0x7523,0x7540,0x7541,0x7781,0x77C1,0x791B,0x799B,0x7A00,
	0x7A01,0x7A03,0x7A09,0x7A23,0x7A40,0x7A41,0x7A81,0x7A84,0x7A88,0x7A9B,0x7AC1,0x7B04,
	0x7C01,0x7C41,0x7C9B,0x7D1B,0x7E00,0x7E01,0x7E04,0x7E0C,0x7E40,0x7E41,0x8100,0x8101,
	0x8103,0x8109,0x8123,0x8140,0x8141,0x8180,0x8181,0x8183,0x8189,0x81A3,0x81C0,0x81C1,
	0x8327,0x83A7,0x8900,0x8901,0x8940,0x8941,0x8980,0x8981,0x89C0,0x89C1,0x8A27,0x8AA7,
	0xA600,0xA601,0xA628,0xA640,0xA641,0xA680,0xA681,0xA6A8,0xA6C0,0xA6C1,0xAD07,0xAD87,
	0xB007,0xB087,0xB401,0xB41B,0xB441,0xB481,0xB49B,0xB4C1,0xB508,0xB588,0xBF87,0xD000,
	0xD001,0xD003,0xD009,0xD023,0xD040,0xD041,0xD080,0xD081,0xD083,0xD089,0xD0A3,0xD0C0,
	0xD0C1,0xD780,0xD781,0xD783,0xD789,0xD7A3,0xD7C0,0xD7C1,0xD800,0xD801,0xD803,0xD809,
	0xD823,0xD840,0xD841,0xDB8C,0xF504,0xF584,0x11304,0x11384,0x11406,0x11486,0x11704,0x11784,
	0x1490C,0x1C880,0x1C881,0x1C884,0x1C886,0x1C893,0x1C894,0x1C8C0,0x1C8C1,0x1C8C3,0x1C8C5,0x1CA80,
	0x1CA81,0x1CA93,0x1CA94,0x1CAC0,0x1CAC1,0x1CAC3,0x1CB80,0x1CB81,0x1CB93,0x1CB94,0x1CBC0,0x1CBC1,
	0x1CBC3,0x1CBC5,0x1CC80,0x1CC81,0x1CC84,0x1CC86,0x1CC88,0x1CC93,0x1CC94,0x1CCC0,0x1CCC1,0x1CCC3,
	0x1CF80,0x1CF81,0x1CF93,0x1CF94,0x1CFC0,0x1CFC1,0x1CFC3,0x1D094,0x1D280,0x1D281,0x1D284,0x1D286,
	0x1D288,0x1D294,0x1D2C0,0x1D2C1,0x1D480,0x1D481,0x1D493,0x1D494,0x1D4C0,0x1D4C1,0x1D4C3,0x1D4C5,
	0x1D645,0x1D745,0x1D880,0x1D881,0x1D884,0x1D886,0x1D893,0x1D894,0x1D8C0,0x1D8C1,0x1D8C2,0x1D8C3,
	0x1D8C5,0x1DA80,0x1DA81,0x1DA93,0x1DA94,0x1DAC0,0x1DAC1,0x1DAC3,0x1DB80,0x1DB81,0x1DB93,0x1DB94,
	0x1DBC0,0x1DBC1,0x1DBC2,0x1DBC3,0x1DBC5,0x1DC80,0x1DC81,0x1DC84,0x1DC86,0x1DC88,0x1DC93,0x1DC94,
	0x1DCC0,0x1DCC1,0x1DCC2,0x1DCC3,0x1DCC4,0x1DF80,0x1DF81,0x1DF93,0x1DF94,0x1DFC0,0x1DFC1,0x1DFC3,
	0x1E093,0x1E094,0x1E0C3,0x1E280,0x1E281,0x1E284,0x1E286,0x1E288,0x1E293,0x1E294,0x1E2C0,0x1E2C1,
	0x1E2C2,0x1E2C3,0x1E2C4,0x1E480,0x1E481,0x1E493,0x1E494,0x1E4C0,0x1E4C1,0x1E4C2,0x1E4C3,0x1E4C5,
	0x1E500,0x1E501,0x1E540,0x1E541,0x1E542,0x1E580,0x1E581,0x1E5C0,0x1E5C1,0x1E5C2,0x1E745,0x1E901,
	0x1E908,0x1E941,0x20308,0x20806,0x20808,0x20981,0x209C1,0x20A80,0x20A86,0x20A88,0x20AC0,0x20B06,
	0x20B08,0x20B88,0x20C00,0x20C04,0x20C06,0x20C08,0x20C40,0x20D01,0x20D41,0x20F08,0x21184,0x21186,
	0x21188,0x2118B,0x21388,0x21588,0x21688,0x21806,0x21808,0x21981,0x219C1,0x21A80,0x21A86,0x21A88,
	0x21AC0,0x21B06,0x21B08,0x21B88,0x21C00,0x21C04,0x21C06,0x21C08,0x21C40,0x21D01,0x21D41,0x21F08,
	0x22184,0x22186,0x22188,0x2218B,0x22388,0x22588,0x22688,0x22B08,0x23A0F,0x23A8F,0x26C08,0x26C88,
	0x27408,0x27488,0xF1B04,0xF1B84,0xF2D04,0xF2D84,0xF3023,0xF30A3,0xF3107,0xF3187,0xF5002,0xF5006,
	0xF5082,0xF5086,0xF5C02,0xF5C82,0xF6602,0xF661B,0xF6682,0xF669B,0xF671B,0xF679B,0xF721B,0xF729B,
	0xF731B,0xF739B,0xF8000,0xF8001,0xF8040,0xF8041,0xF8042,0xF8045,0xF8080,0xF8081,0xF80C0,0xF80C1,
	0xF80C2,0xF80C5,0xF8145,0xF81C5,0xF8245,0xF82C5,0xF8345,0xF83C5,0xF8400,0xF8401,0xF8440,0xF8441,
	0xF8442,0xF8445,0xF8480,0xF8481,0xF84C0,0xF84C1,0xF84C2,0xF84C5,0xF8545,0xF85C5,0xF8645,0xF86C5,
	0xF8745,0xF87C5,0xF8800,0xF8801,0xF8840,0xF8841,0xF8880,0xF8881,0xF88C0,0xF88C1,0xF8C00,0xF8C01,
	0xF8C40,0xF8C41,0xF8C80,0xF8C81,0xF8CC0,0xF8CC1,0xF9000,0xF9001,0xF9040,0xF9041,0xF9042,0xF9045,
	0xF9080,0xF9081,0xF90C0,0xF90C1,0xF90C2,0xF90C5,0xF9145,0xF91C5,0xF9245,0xF92C5,0xF9345,0xF93C5,
	0xF9400,0xF9401,0xF9440,0xF9441,0xF9442,0xF9445,0xF9480,0xF9481,0xF94C0,0xF94C1,0xF94C2,0xF94C5,
	0xF9545,0xF95C5,0xF9645,0xF96C5,0xF9745,0xF97C5,0xF9800,0xF9801,0xF9840,0xF9841,0xF9842,0xF9880,
	0xF9881,0xF98C0,0xF98C1,0xF98C2,0xF9C00,0xF9C01,0xF9C40,0xF9C41,0xF9C42,0xF9C80,0xF9C81,0xF9CC0,
	0xF9CC1,0xF9CC2,0xFA000,0xFA001,0xFA040,0xFA041,0xFA080,0xFA081,0xFA0C0,0xFA0C1,0xFA400,0xFA401,
	0xFA440,0xFA441,0xFA480,0xFA481,0xFA4C0,0xFA4C1,0xFA800,0xFA801,0xFA840,0xFA841,0xFA842,0xFA880,
	0xFA881,0xFA8C0,0xFA8C1,0xFA8C2,0xFAC80,0xFAC81,0xFACC0,0xFACC1,0xFACC2,0xFB000,0xFB001,0xFB040,
	0xFB041,0xFB042,0xFB045,0xFB080,0xFB081,0xFB0C0,0xFB0C1,0xFB0C2,0xFB0C5,0xFB145,0xFB1C5,0xFB245,
	0xFB2C5,0xFB345,0xFB3C5,0xFB400,0xFB401,0xFB440,0xFB441,0xFB442,0xFB445,0xFB480,0xFB481,0xFB4C0,
	0xFB4C1,0xFB4C2,0xFB4C5,0xFB545,0xFB5C5,0xFB645,0xFB6C5,0xFB745,0xFB7C5,0xFB845,0xFB8C5,0xFBA45,
	0xFBAC5,0xFBE45,0xFBEC5,0xFC000,0xFC001,0xFC040,0xFC041,0xFC042,0xFC080,0xFC081,0xFC0C0,0xFC0C1,
	0xFC0C2,0xFC400,0xFC401,0xFC440,0xFC441,0xFC442,0xFC480,0xFC481,0xFC4C0,0xFC4C1,0xFC4C2,0xFC800,
	0xFC801,0xFC840,0xFC841,0xFC842,0xFC880,0xFC881,0xFC8C0,0xFC8C1,0xFC8C2,0xFCC00,0xFCC01,0xFCC40,
	0xFCC41,0xFCC42,0xFCC80,0xFCC81,0xFCCC0,0xFCCC1,0xFCCC2,0xFD000,0xFD001,0xFD040,0xFD041,0xFD042,
	0xFD080,0xFD081,0xFD0C0,0xFD0C1,0xFD0C2,0xFD400,0xFD401,0xFD440,0xFD441,0xFD442,0xFD480,0xFD481,
	0xFD4C0,0xFD4C1,0xFD4C2,0xFD980,0xFD981,0xFD993,0xFD994,0xFD9C0,0xFD9C1,0xFD9C2,0xFD9C3,0xFDB45,
	0xFDE13,0xFDE14,0xFDE43,0xFDF00,0xFDF01,0xFDF04,0xFDF06,0xFDF08,0xFDF13,0xFDF14,0xFDF40,0xFDF41,
	0xFDF42,0xFDF43,0xFDF44,0xFE180,0xFE181,0xFE193,0xFE194,0xFE1C0,0xFE1C1,0xFE1C2,0xFE1C3,0xFE345,
	0xFE613,0xFE614,0xFE643,0xFF980,0xFF981,0xFF993,0xFF994,0xFF9C0,0xFF9C1,0xFF9C2,0xFF9C3,0xFFB45,
	0xFFE13,0xFFE14,0xFFE43
};

int tvCmpVal[TV_CMP_N]={
	0xC0,0xC1,0xC2,0xC3,0x100,0x102,0x226,0xC4,0x1EA2,0xC5,0x1CD,0x200,
	0x202,0x1EA0,0x1E00,0x104,0xC0,0xC1,0x1E02,0x1E04,0x1E06,0x106,0x108,0x10A,
	0x10C,0xC7,0x106,0x1E0A,0x10E,0x1E0C,0x1E10,0x1E12,0x1E0E,0xC8,0xC9,0xCA,
	0x1EBC,0x112,0x114,0x116,0xCB,0x1EBA,0x11A,0x204,0x206,0x1EB8,0x228,0x118,
	0x1E18,0x1E1A,0xC8,0xC9,0x1E1E,0x1F4,0x11C,0x1E20,0x11E,0x120,0x1E6,0x122,
	0x1F4,0x124,0x1E22,0x1E26,0x21E,0x1E24,0x1E28,0x1E2A,0xCC,0xCD,0xCE,0x128,
	0x12A,0x12C,0x130,0xCF,0x1EC8,0x1CF,0x208,0x20A,0x1ECA,0x12E,0x1E2C,0xCC,
	0xCD,0x1E2E,0x134,0x1E30,0x1E8,0x1E32,0x136,0x1E34,0x1E30,0x139,0x13D,0x1E36,
	0x13B,0x1E3C,0x1E3A,0x139,0x1E3E,0x1E40,0x1E42,0x1E3E,0x1F8,0x143,0xD1,0x1E44,
	0x147,0x1E46,0x145,0x1E4A,0x1E48,0x1F8,0x143,0xD2,0xD3,0xD4,0xD5,0x14C,
	0x14E,0x22E,0xD6,0x1ECE,0x150,0x1D1,0x20C,0x20E,0x1A0,0x1ECC,0x1EA,0xD2,
	0xD3,0x1E54,0x1E56,0x1E54,0x154,0x1E58,0x158,0x210,0x212,0x1E5A,0x156,0x1E5E,
	0x154,0x15A,0x15C,0x1E60,0x160,0x1E62,0x218,0x15E,0x15A,0x1E6A,0x164,0x1E6C,
	0x21A,0x162,0x1E70,0x1E6E,0xD9,0xDA,0xDB,0x168,0x16A,0x16C,0xDC,0x1EE6,
	0x16E,0x170,0x1D3,0x214,0x216,0x1AF,0x1EE4,0x1E72,0x172,0x1E76,0x1E74,0xD9,
	0xDA,0x1D7,0x1E7C,0x1E7E,0x1E80,0x1E82,0x174,0x1E86,0x1E84,0x1E88,0x1E80,0x1E82,
	0x1E8A,0x1E8C,0x1EF2,0xDD,0x176,0x1EF8,0x232,0x1E8E,0x178,0x1EF6,0x1EF4,0x1EF2,
	0xDD,0x179,0x1E90,0x17B,0x17D,0x1E92,0x1E94,0x179,0xE0,0xE1,0xE2,0xE3,
	0x101,0x103,0x227,0xE4,0x1EA3,0xE5,0x1CE,0x201,0x203,0x1EA1,0x1E01,0x105,
	0xE0,0xE1,0x1E03,0x1E05,0x1E07,0x107,0x109,0x10B,0x10D,0xE7,0x107,0x1E0B,
	0x10F,0x1E0D,0x1E11,0x1E13,0x1E0F,0xE8,0xE9,0xEA,0x1EBD,0x113,0x115,0x117,
	0xEB,0x1EBB,0x11B,0x205,0x207,0x1EB9,0x229,0x119,0x1E19,0x1E1B,0xE8,0xE9,
	0x1E1F,0x1F5,0x11D,0x1E21,0x11F,0x121,0x1E7,0x123,0x1F5,0x125,0x1E23,0x1E27,
	0x21F,0x1E25,0x1E29,0x1E2B,0x1E96,0xEC,0xED,0xEE,0x129,0x12B,0x12D,0xEF,
	0x1EC9,0x1D0,0x209,0x20B,0x1ECB,0x12F,0x1E2D,0xEC,0xED,0x1E2F,0x135,0x1F0,
	0x1E31,0x1E9,0x1E33,0x137,0x1E35,0x1E31,0x13A,0x13E,0x1E37,0x13C,0x1E3D,0x1E3B,
	0x13A,0x1E3F,0x1E41,0x1E43,0x1E3F,0x1F9,0x144,0xF1,0x1E45,0x148,0x1E47,0x146,
	0x1E4B,0x1E49,0x1F9,0x144,0xF2,0xF3,0xF4,0xF5,0x14D,0x14F,0x22F,0xF6,
	0x1ECF,0x151,0x1D2,0x20D,0x20F,0x1A1,0x1ECD,0x1EB,0xF2,0xF3,0x1E55,0x1E57,
	0x1E55,0x155,0x1E59,0x159,0x211,0x213,0x1E5B,0x157,0x1E5F,0x155,0x15B,0x15D,
	0x1E61,0x161,0x1E63,0x219,0x15F,0x15B,0x1E6B,0x1E97,0x165,0x1E6D,0x21B,0x163,
	0x1E71,0x1E6F,0xF9,0xFA,0xFB,0x169,0x16B,0x16D,0xFC,0x1EE7,0x16F,0x171,
	0x1D4,0x215,0x217,0x1B0,0x1EE5,0x1E73,0x173,0x1E77,0x1E75,0xF9,0xFA,0x1D8,
	0x1E7D,0x1E7F,0x1E81,0x1E83,0x175,0x1E87,0x1E85,0x1E98,0x1E89,0x1E81,0x1E83,0x1E8B,
	0x1E8D,0x1EF3,0xFD,0x177,0x1EF9,0x233,0x1E8F,0xFF,0x1EF7,0x1E99,0x1EF5,0x1EF3,
	0xFD,0x17A,0x1E91,0x17C,0x17E,0x1E93,0x1E95,0x17A,0x1EA6,0x1EA4,0x1EAA,0x1EA8,
	0x1EAC,0x1EA6,0x1EA4,0x1DE,0x1FA,0x1FA,0x1FC,0x1E2,0x1FC,0x1E08,0x1E08,0x1EC0,
	0x1EBE,0x1EC4,0x1EC2,0x1EC6,0x1EC0,0x1EBE,0x1E2E,0x1E2E,0x1EDC,0x1EDA,0x1ED2,0x1ED0,
	0x1ED6,0x1ED4,0x1ED8,0x1ED2,0x1ED0,0x1E4C,0x22C,0x1E4E,0x1EE0,0x1E4C,0x22A,0x1FE,
	0x1FE,0x1EEA,0x1EE8,0x1DB,0x1D7,0x1D5,0x1D9,0x1DB,0x1D7,0x1EA7,0x1EA5,0x1EAB,
	0x1EA9,0x1EAD,0x1EA7,0x1EA5,0x1DF,0x1FB,0x1FB,0x1FD,0x1E3,0x1FD,0x1E09,0x1E09,
	0x1EC1,0x1EBF,0x1EC5,0x1EC3,0x1EC7,0x1EC1,0x1EBF,0x1E2F,0x1E2F,0x1EDD,0x1EDB,0x1ED3,
	0x1ED1,0x1ED7,0x1ED5,0x1ED9,0x1ED3,0x1ED1,0x1E4D,0x22D,0x1E4F,0x1EE1,0x1E4D,0x22B,
	0x1FF,0x1FF,0x1EEB,0x1EE9,0x1DC,0x1D8,0x1D6,0x1DA,0x1DC,0x1D8,0x1EB0,0x1EAE,
	0x1EB4,0x1EB2,0x1EB6,0x1EB0,0x1EAE,0x1EB1,0x1EAF,0x1EB5,0x1EB3,0x1EB7,0x1EB1,0x1EAF,
	0x1E08,0x1E09,0x1E14,0x1E16,0x1E14,0x1E16,0x1E15,0x1E17,0x1E15,0x1E17,0x1E1C,0x1E1D,
	0x1E50,0x1E52,0x1EC,0x1E50,0x1E52,0x1E51,0x1E53,0x1ED,0x1E51,0x1E53,0x1E64,0x1E65,
	0x1E66,0x1E67,0x1E78,0x1EEE,0x1E78,0x1E79,0x1EEF,0x1E79,0x1E7A,0x1E7B,0x1E9B,0x1EDC,
	0x1EDA,0x1EE0,0x1EDE,0x1EE2,0x1EDC,0x1EDA,0x1EDD,0x1EDB,0x1EE1,0x1EDF,0x1EE3,0x1EDD,
	0x1EDB,0x1EEA,0x1EE8,0x1EEE,0x1EEC,0x1EF0,0x1EEA,0x1EE8,0x1EEB,0x1EE9,0x1EEF,0x1EED,
	0x1EF1,0x1EEB,0x1EE9,0x1EE,0x1EC,0x1ED,0x1E0,0x1E1,0x1E1C,0x1E1D,0x230,0x231,
	0x1EF,0x1FBA,0x386,0x1FB9,0x1FB8,0x1F08,0x1F09,0x1FBA,0x386,0x1F08,0x1FBC,0x1FC8,
	0x388,0x1F18,0x1F19,0x1FC8,0x388,0x1F18,0x1FCA,0x389,0x1F28,0x1F29,0x1FCA,0x389,
	0x1F28,0x1FCC,0x1FDA,0x38A,0x1FD9,0x1FD8,0x3AA,0x1F38,0x1F39,0x1FDA,0x38A,0x1F38,
	0x1FF8,0x38C,0x1F48,0x1F49,0x1FF8,0x38C,0x1F48,0x1FEC,0x1FEA,0x38E,0x1FE9,0x1FE8,
	0x3AB,0x1F59,0x1FEA,0x38E,0x1FFA,0x38F,0x1F68,0x1F69,0x1FFA,0x38F,0x1F68,0x1FFC,
	0x1FB4,0x1FC4,0x1F70,0x3AC,0x1FB1,0x1FB0,0x1F00,0x1F01,0x1F70,0x3AC,0x1FB6,0x1F00,
	0x1FB3,0x1F72,0x3AD,0x1F10,0x1F11,0x1F72,0x3AD,0x1F10,0x1F74,0x3AE,0x1F20,0x1F21,
	0x1F74,0x3AE,0x1FC6,0x1F20,0x1FC3,0x1F76,0x3AF,0x1FD1,0x1FD0,0x3CA,0x1F30,0x1F31,
	0x1F76,0x3AF,0x1FD6,0x1F30,0x390,0x1F78,0x3CC,0x1F40,0x1F41,0x1F78,0x3CC,0x1F40,
	0x1FE4,0x1FE5,0x1FE4,0x1F7A,0x3CD,0x1FE1,0x1FE0,0x3CB,0x1F50,0x1F51,0x1F7A,0x3CD,
	0x1FE6,0x1F50,0x3B0,0x1F7C,0x3CE,0x1F60,0x1F61,0x1F7C,0x3CE,0x1FF6,0x1F60,0x1FF3,
	0x1FD2,0x390,0x1FD2,0x390,0x1FD7,0x1FE2,0x3B0,0x1FE2,0x3B0,0x1FE7,0x1FF4,0x3D3,
	0x3D4,0x3D3,0x407,0x4D0,0x4D2,0x403,0x403,0x400,0x4D6,0x401,0x400,0x4C1,
	0x4DC,0x4DE,0x40D,0x4E2,0x419,0x4E4,0x40D,0x40C,0x40C,0x4E6,0x4EE,0x40E,
	0x4F0,0x4F2,0x4F4,0x4F8,0x4EC,0x4D1,0x4D3,0x453,0x453,0x450,0x4D7,0x451,
	0x450,0x4C2,0x4DD,0x4DF,0x45D,0x4E3,0x439,0x4E5,0x45D,0x45C,0x45C,0x4E7,
	0x4EF,0x45E,0x4F1,0x4F3,0x4F5,0x4F9,0x4ED,0x457,0x476,0x477,0x4DA,0x4DB,
	0x4EA,0x4EB,0x1E38,0x1E39,0x1E5C,0x1E5D,0x1E68,0x1E69,0x1E68,0x1E69,0x1EAC,0x1EB6,
	0x1EAD,0x1EB7,0x1EC6,0x1EC7,0x1ED8,0x1EE2,0x1ED9,0x1EE3,0x1EDE,0x1EDF,0x1EF0,0x1EF1,
	0x1EEC,0x1EED,0x1F02,0x1F04,0x1F02,0x1F04,0x1F06,0x1F80,0x1F03,0x1F05,0x1F03,0x1F05,
	0x1F07,0x1F81,0x1F82,0x1F83,0x1F84,0x1F85,0x1F86,0x1F87,0x1F0A,0x1F0C,0x1F0A,0x1F0C,
	0x1F0E,0x1F88,0x1F0B,0x1F0D,0x1F0B,0x1F0D,0x1F0F,0x1F89,0x1F8A,0x1F8B,0x1F8C,0x1F8D,
	0x1F8E,0x1F8F,0x1F12,0x1F14,0x1F12,0x1F14,0x1F13,0x1F15,0x1F13,0x1F15,0x1F1A,0x1F1C,
	0x1F1A,0x1F1C,0x1F1B,0x1F1D,0x1F1B,0x1F1D,0x1F22,0x1F24,0x1F22,0x1F24,0x1F26,0x1F90,
	0x1F23,0x1F25,0x1F23,0x1F25,0x1F27,0x1F91,0x1F92,0x1F93,0x1F94,0x1F95,0x1F96,0x1F97,
	0x1F2A,0x1F2C,0x1F2A,0x1F2C,0x1F2E,0x1F98,0x1F2B,0x1F2D,0x1F2B,0x1F2D,0x1F2F,0x1F99,
	0x1F9A,0x1F9B,0x1F9C,0x1F9D,0x1F9E,0x1F9F,0x1F32,0x1F34,0x1F32,0x1F34,0x1F36,0x1F33,
	0x1F35,0x1F33,0x1F35,0x1F37,0x1F3A,0x1F3C,0x1F3A,0x1F3C,0x1F3E,0x1F3B,0x1F3D,0x1F3B,
	0x1F3D,0x1F3F,0x1F42,0x1F44,0x1F42,0x1F44,0x1F43,0x1F45,0x1F43,0x1F45,0x1F4A,0x1F4C,
	0x1F4A,0x1F4C,0x1F4B,0x1F4D,0x1F4B,0x1F4D,0x1F52,0x1F54,0x1F52,0x1F54,0x1F56,0x1F53,
	0x1F55,0x1F53,0x1F55,0x1F57,0x1F5B,0x1F5D,0x1F5B,0x1F5D,0x1F5F,0x1F62,0x1F64,0x1F62,
	0x1F64,0x1F66,0x1FA0,0x1F63,0x1F65,0x1F63,0x1F65,0x1F67,0x1FA1,0x1FA2,0x1FA3,0x1FA4,
	0x1FA5,0x1FA6,0x1FA7,0x1F6A,0x1F6C,0x1F6A,0x1F6C,0x1F6E,0x1FA8,0x1F6B,0x1F6D,0x1F6B,
	0x1F6D,0x1F6F,0x1FA9,0x1FAA,0x1FAB,0x1FAC,0x1FAD,0x1FAE,0x1FAF,0x1FB2,0x1FB4,0x1FC2,
	0x1FC4,0x1FF2,0x1FF4,0x1F82,0x1F84,0x1F82,0x1F84,0x1F86,0x1F83,0x1F85,0x1F83,0x1F85,
	0x1F87,0x1F8A,0x1F8C,0x1F8A,0x1F8C,0x1F8E,0x1F8B,0x1F8D,0x1F8B,0x1F8D,0x1F8F,0x1F92,
	0x1F94,0x1F92,0x1F94,0x1F96,0x1F93,0x1F95,0x1F93,0x1F95,0x1F97,0x1F9A,0x1F9C,0x1F9A,
	0x1F9C,0x1F9E,0x1F9B,0x1F9D,0x1F9B,0x1F9D,0x1F9F,0x1FA2,0x1FA4,0x1FA2,0x1FA4,0x1FA6,
	0x1FA3,0x1FA5,0x1FA3,0x1FA5,0x1FA7,0x1FAA,0x1FAC,0x1FAA,0x1FAC,0x1FAE,0x1FAB,0x1FAD,
	0x1FAB,0x1FAD,0x1FAF,0x1FB2,0x1FB4,0x1F80,0x1F81,0x1FB2,0x1FB4,0x1FB7,0x1F80,0x1FB7,
	0x1F88,0x1F89,0x1F88,0x1F76,0x3AF,0x1FD1,0x1FD0,0x3CA,0x1F30,0x1F31,0x1F76,0x3AF,
	0x1FD6,0x1F30,0x390,0x1FC2,0x1FC4,0x1F90,0x1F91,0x1FC2,0x1FC4,0x1FC7,0x1F90,0x1FC7,
	0x1F98,0x1F99,0x1F98,0x1FF2,0x1FF4,0x1FA0,0x1FA1,0x1FF2,0x1FF4,0x1FF7,0x1FA0,0x1FF7,
	0x1FA8,0x1FA9,0x1FA8
};

// The character base and combining mark m compose into, or -1.
int TvCompose(int base, int m)
{
	if(base>=0x2000)return -1;
	int key=(base<<7)|(m-0x300);
	int lo=0;
	int hi=TV_CMP_N-1;
	while(lo<=hi)
	{
		int mid=(lo+hi)/2;
		int k=tvCmpKey[mid];
		if(k==key)return tvCmpVal[mid];
		if(k<key)lo=mid+1;
		else hi=mid-1;
	}
	return -1;
}

// Decodes the UTF-8 character at s[i] and moves i past it, with the combining marks
// (U+0300..U+036F) after it: one cell, as the terminal shows them. A letter and a
// mark Unicode composes give the composed letter ("i" and U+0308 make "ї"); a mark
// that does not compose is passed over. Invalid bytes give '?'.
int TvUtf8(char* s, int& i)
{
	// most text is ASCII with no mark after it (the bytes of marks, as all above
	// 0x7F, read as negative)
	int c=s[i];
	if((c>0)&&(s[i+1]>=0))
	{
		i++;
		return c;
	}
	int v=TvUtf8One(s,i);
	if(v==0)return v;
	// the marks are CC 80 .. CD AF in UTF-8
	while(true)
	{
		int b0=(unsigned char)s[i];
		if((b0!=0xCC)&&(b0!=0xCD))break;
		int j=i;
		int m=TvUtf8One(s,j);
		if((m<0x300)||(m>0x36F))break;
		i=j;
		int c=TvCompose(v,m);
		if(c>=0)v=c;
	}
	return v;
}

// The number of screen columns a string takes.
int TvCols(char* s)
{
	int n=0;
	int i=0;
	while(s[i]!=0)
	{
		TvUtf8(s,i);
		n++;
	}
	return n;
}

// The columns taken by the bytes from a up to b, which are character boundaries.
int TvColsBetween(char* s, int a, int b)
{
	int n=0;
	while(a<b)
	{
		TvUtf8(s,a);
		n++;
	}
	return n;
}

// The byte offset of the character before byte offset i.
int TvPrevChar(char* s, int i)
{
	int p=0;
	int q=0;
	while(q<i)
	{
		p=q;
		TvUtf8(s,q);
	}
	return p;
}

// Draws at most maxCols columns. Returns the column after the text.
int TvTextN(int x, int y, char* s, int at, int maxCols)
{
	int i=0;
	int n=0;
	while((s[i]!=0)&&(n<maxCols))
	{
		TvPut(x,y,TvUtf8(s,i),at);
		x++;
		n++;
	}
	return x;
}

int TvText(int x, int y, char* s, int at)
{
	return TvTextN(x,y,s,at,1000000);
}

// "~F~ile": text between tildes is drawn in the hot colour; "~~" is a tilde. The
// rest is UTF-8, a character a cell as in TvText.
int TvHotText(int x, int y, char* s, int at, int hot)
{
	int i=0;
	int cur=at;
	while(s[i]!=0)
	{
		if((s[i]=='~')&&(s[i+1]=='~'))
		{
			TvPut(x,y,'~',cur);
			x++;
			i=i+2;
		}
		else if(s[i]=='~')
		{
			cur=(cur==at)?hot:at;
			i++;
		}
		else
		{
			TvPut(x,y,TvUtf8(s,i),cur);
			x++;
		}
	}
	return x;
}

// The cells TvHotText takes.
int HotLen(char* s)
{
	int n=0;
	int i=0;
	while(s[i]!=0)
	{
		if((s[i]=='~')&&(s[i+1]=='~'))
		{
			n++;
			i=i+2;
		}
		else if(s[i]=='~')i++;
		else
		{
			TvUtf8(s,i);
			n++;
		}
	}
	return n;
}

int LowerKey(int c)
{
	if((c>='A')&&(c<='Z'))
		return c+32;
	return c;
}

// The lower-case hot character of "~F~ile", or 0.
int HotChar(char* s)
{
	int i=0;
	while(s[i]!=0)
	{
		if((s[i]=='~')&&(s[i+1]=='~'))i++;
		else if(s[i]=='~')
		{
			int j=i+1;
			return LowerKey(TvUtf8(s,j));
		}
		i++;
	}
	return 0;
}

void TvFrame(int x, int y, int w, int h, int dbl, int at)
{
	int hz=G_HORZ;
	int vt=G_VERT;
	int tl=G_TL;
	int tr=G_TR;
	int bl=G_BL;
	int br=G_BR;
	if(dbl)
	{
		hz=G_DHORZ;
		vt=G_DVERT;
		tl=G_DTL;
		tr=G_DTR;
		bl=G_DBL;
		br=G_DBR;
	}
	for(int i=1;i<w-1;i++)
	{
		TvPut(x+i,y,hz,at);
		TvPut(x+i,y+h-1,hz,at);
	}
	for(int j=1;j<h-1;j++)
	{
		TvPut(x,y+j,vt,at);
		TvPut(x+w-1,y+j,vt,at);
	}
	TvPut(x,y,tl,at);
	TvPut(x+w-1,y,tr,at);
	TvPut(x,y+h-1,bl,at);
	TvPut(x+w-1,y+h-1,br,at);
}

// Darkens what is under the shadow and keeps the characters visible.
// A cell under a window's shadow. Cells of the theme's colours take the shadow's;
// cells of colours of their own (the desktop gradient, pictures) keep their pattern
// and get darker, since the shadow's two colours would turn their half blocks into
// stripes. A shadow falls on a cell once a redraw: a cell already in shadow (it has
// the attribute a shadow gave it this redraw) stays as it is.
int tvShadeGen=0;            // counts redraws
int tvShadeG[TV_CELLS];      // the redraw a shadow last fell on the cell in
int tvShadeAt[TV_CELLS];     // and the attribute it gave it

void TvShadowSet(int i, int at);

void TvShadowCell(int px, int py)
{
	if((px<clipX0)||(px>=clipX1)||(py<clipY0)||(py>=clipY1))return;
	int i=py*TV_MAXW+px;
	int at=tvAt[i];
	if((tvShadeG[i]==tvShadeGen)&&(tvShadeAt[i]==at))return;
	TvShadowSet(i,at);
	tvShadeG[i]=tvShadeGen;
	tvShadeAt[i]=tvAt[i];
}

void TvShadowSet(int i, int at)
{
	if(at&TV_RGB)
	{
		int f=TvTo15(TvShade(TvAtFg(at)));
		int b=TvTo15(TvShade(TvAtBg(at)));
		tvAt[i]=TV_RGB|(f<<15)|b;
		return;
	}
	if(at&TV_ROLE)
	{
		int r=at&255;
		if((r>=R_GRAD)&&(r<R_GRAD+TV_MAXH))
		{
			tvAt[i]=TV_ROLE|(r+TV_MAXH);
			return;
		}
		// already a gradient row in shadow
		if((r>=R_GRAD+TV_MAXH)&&(r<R_GRAD+TV_MAXH*2))return;
	}
	else if(at&TV_C256)
	{
		int f=TvToPal(TvShade(tvRgb256[(at>>8)&255]));
		int b=TvToPal(TvShade(tvRgb256[at&255]));
		tvAt[i]=TV_C256|(f<<8)|b;
		return;
	}
	tvAt[i]=A_SHADOW;
}

void TvShadow(int x, int y, int w, int h)
{
	for(int j=1;j<=h;j++)
		for(int i=0;i<2;i++)
			TvShadowCell(x+w+i,y+j);
	for(int i=2;i<w;i++)
		TvShadowCell(x+i,y+h);
}

// A vertical scroll bar with arrows and a thumb.
void TvVBar(int x, int y, int h, int pos, int max, int at)
{
	TvPut(x,y,G_UP,at);
	TvPut(x,y+h-1,G_DOWN,at);
	for(int j=1;j<h-1;j++)
		TvPut(x,y+j,G_MEDIUM,at);
	if(h<3)
		return;
	int t=0;
	if(max>0)
		t=pos*(h-3)/max;
	TvPut(x,y+1+t,G_BOX,at);
}

// Where a click at row my lands: 0 up arrow, 1 page up, 2 thumb, 3 page down, 4 down arrow.
int TvVBarHit(int y, int h, int pos, int max, int my)
{
	if(my<=y)return 0;
	if(my>=y+h-1)return 4;
	int t=0;
	if(max>0)
		t=pos*(h-3)/max;
	if(my<y+1+t)return 1;
	if(my>y+1+t)return 3;
	return 2;
}

// The scroll position for a thumb dragged to row my, the inverse of the thumb
// placement in TvVBar. Rounds up so that the thumb lands on the row under the mouse.
int TvVBarPos(int y, int h, int max, int my)
{
	int cells=h-3;
	if(cells<=0)return 0;
	int row=my-(y+1);
	if(row<0)row=0;
	if(row>cells)row=cells;
	return (row*max+cells-1)/cells;
}

// ---------------------------------------------------------------- windows and controls

#define TV_MAXWIN 16
#define TV_MAXNUM 12   // windows other than modal dialogs; the rest are kept for those
#define TV_MAXCTL 96

#define C_LABEL 0
#define C_BUTTON 1
#define C_CHECK 2
#define C_RADIO 3
#define C_INPUT 4
#define C_LIST 5
#define C_SLIDER 6    // val from 0 to count
#define C_PROGRESS 7  // val from 0 to count, shown as a bar with the percentage
#define C_COMBO 8     // val is the item picked from a drop-down list, items as for C_LIST
#define C_VIEW 9      // an area the application draws in TvAppDraw and serves in TvAppKey
                      // (when it has the focus) and TvAppMouse; a press captures the mouse

#define CM_OK 1
#define CM_CANCEL 2
#define CM_YES 3
#define CM_NO 4
#define CM_NEXT 10
#define CM_PREV 11
#define CM_ZOOM 12
#define CM_CLOSE 13
#define CM_CASCADE 14
#define CM_TILE 15
#define CM_MENU 16
#define CM_WINLIST 17   // the window list dialog
#define CM_WINGO 20     // CM_WINGO+w brings window w to the front (the Windows menu)
#define CM_USER 100

#define WF_RESIZE 1
#define WF_DIALOG 2
#define WF_HELP 4    // the cyan of Turbo Vision's help windows

struct TWin
{
	int used;
	int type;
	int flags;
	int modal;
	int result;
	int num;
	int x;
	int y;
	int w;
	int h;
	int zoomed;
	int zx;
	int zy;
	int zw;
	int zh;
	int snapped;  // 1 or 2: dropped on the left or right edge (tvSnap)
	int sw;       // the size before that, back when it is dragged away
	int sh;
	int mw;       // a dialog's size when first resized (tvDlgResize), its smallest;
	int mh;       // 0 before
	int focus;
	int a;
	int b;
	int c;
	int d;
	int e;
	int f;
	char title[48];
};

struct TCtl
{
	int used;
	int win;
	int type;
	int x;
	int y;
	int w;
	int h;
	int val;
	int top;
	int cmd;
	int isDefault;
	int group;
	int virt;   // a list asks TvAppListItem for its items
	int count;  // the item count of a virtual list
	int hist;   // an input's history list (TvInputHistory), 0 for none
	int hpos;   // the entry it shows, -1 for what was being typed
	int anchor; // how it follows a resized dialog: 1 wider, 2 taller, 4 down,
	            // 8 right, 16 right by half (TvDlgAnchors)
	char text[200];
};

TWin tvWin[TV_MAXWIN];
int tvWinDirty[TV_MAXWIN];  // set by the program for a window with unsaved changes;
                            // the window list marks it with *
TCtl tvCtl[TV_MAXCTL];

// ---------------------------------------------------------------- input history

// Lists 1..TV_HISTS of what was typed in inputs, newest first. An input given one
// with TvInputHistory goes through it with Up and Down; what an input holds when its
// modal dialog ends with CM_OK goes to the front of the list.
#define TV_HISTS 16
#define TV_HISTN 20
char tvHist[64000];       // TV_HISTS*TV_HISTN entries of 200
int tvHistN[TV_HISTS];
char tvHistDraft[200];    // what was typed before Up went into the history

char* TvHistAt(int id, int k)
{
	return &tvHist[((id-1)*TV_HISTN+k)*200];
}

int TvSameText(char* a, char* b)
{
	int i=0;
	while(a[i]==b[i])
	{
		if(a[i]==0)return 1;
		i++;
	}
	return 0;
}

void TvHistAdd(int id, char* text)
{
	if((id<1)||(id>TV_HISTS))return;
	if(text[0]==0)return;
	int n=tvHistN[id-1];
	// an entry already there moves to the front
	int at=n;
	for(int k=0;k<n;k++)
		if(TvSameText(TvHistAt(id,k),text))at=k;
	if(at==n)
	{
		if(n<TV_HISTN)n++;
		at=n-1;
	}
	for(int k=at;k>0;k--)
		StrCpy(TvHistAt(id,k),TvHistAt(id,k-1),200);
	StrCpy(TvHistAt(id,0),text,200);
	tvHistN[id-1]=n;
}

void TvInputHistory(int ctl, int id)
{
	if(ctl<0)return;
	tvCtl[ctl].hist=id;
	tvCtl[ctl].hpos=-1;
}

void TvComboOpen(int id);

// Up and Down in input id with a history, and Alt+Down or F4 for its list. Returns 1
// if the key was used.
int TvHistKey(int id, int key)
{
	TCtl& c=tvCtl[id];
	if((c.hist<1)||(c.hist>TV_HISTS))return 0;
	if((key==K_F4)||((key==K_DOWN)&&(evMod&(MOD_ALT|MOD_CTRL))))
	{
		TvComboOpen(id);
		return 1;
	}
	int n=tvHistN[c.hist-1];
	int to=c.hpos;
	if(key==K_UP)to++;
	else if(key==K_DOWN)to--;
	else return 0;
	if((to>=n)||(to<-1))return 1;
	if(c.hpos==-1)StrCpy(&tvHistDraft[0],&c.text[0],200);
	if(to==-1)StrCpy(&c.text[0],&tvHistDraft[0],200);
	else StrCpy(&c.text[0],TvHistAt(c.hist,to),200);
	c.hpos=to;
	c.val=StrLen(&c.text[0]);
	c.top=0;
	return 1;
}

// The inputs of a dialog that ended with OK give their text to their histories.
void TvHistKeep(int win)
{
	for(int i=0;i<TV_MAXCTL;i++)
		if(tvCtl[i].used)
			if((tvCtl[i].win==win)&&(tvCtl[i].type==C_INPUT)&&(tvCtl[i].hist>0))
				TvHistAdd(tvCtl[i].hist,&tvCtl[i].text[0]);
}

// The histories as lines "id<TAB>text", oldest first so that loading keeps the order.
int TvHistSave(char* path)
{
	if(!fs_save_begin(path))return 0;
	int ok=1;
	char line[220];
	for(int id=1;id<=TV_HISTS;id++)
		for(int k=tvHistN[id-1]-1;k>=0;k--)
		{
			snprintf(&line[0],220,"%d\t%s\n",id,TvHistAt(id,k));
			if(ok)ok=fs_save_write(&line[0],StrLen(&line[0]));
		}
	return fs_save_end(ok);
}

void TvHistLoad(char* path)
{
	char* buf=malloc(TV_HISTS*TV_HISTN*220+16);
	int n=fs_load(path,buf,TV_HISTS*TV_HISTN*220);
	if(n<=0)
	{
		free(buf);
		return;
	}
	buf[n]=0;
	int i=0;
	char text[200];
	while(i<n)
	{
		int id=0;
		while((buf[i]>='0')&&(buf[i]<='9'))
		{
			id=id*10+buf[i]-'0';
			i++;
		}
		int o=0;
		if(buf[i]==9)
		{
			i++;
			while((i<n)&&(buf[i]!=10))
			{
				if(o<199)
				{
					text[o]=buf[i];
					o++;
				}
				i++;
			}
		}
		text[o]=0;
		while((i<n)&&(buf[i]!=10))i++;
		i++;
		TvHistAdd(id,&text[0]);
	}
	free(buf);
}
int tvZ[TV_MAXWIN];  // back to front
int tvNZ=0;
int tvRunning=1;
int tvMenuKey=K_F10; // opens the menu bar; a program may set another key before TvStart
int tvKeyGrab=-1;    // a window whose TvAppKey gets keys before the keyboard map, or -1
int tvTickMs=0;      // set above 0 for a TvAppTick timer, for animation and games
int tvNextTick=0;
int tvScreenTaken=0; // the program draws the whole screen itself and calls TvFlush, as a
                     // screen saver does; the next key or click only clears this

#define TV_COMBOROWS 8
int comboCtl=-1;     // the combo box whose list is open, or -1
int comboSel=0;
int comboTop=0;

int dragWin=-1;
int dragMode=0;      // 1 move, 2 resize, 3 pressed control, 4 captured by the app, 5 list thumb,
                     // 6 slider, 7 pressed close or zoom box (dragCtl 1 or 2), 8 pressed
                     // status line item (dragCtl its number); 3, 7 and 8 act on release
int dragDX=0;
int dragDY=0;
int dragCtl=-1;
int dragW=0;         // the size of a window being resized, before the last move
int dragH=0;
int pressedInside=0;
int tvTitleWin=-1;   // the window whose title was clicked last, and when, for double clicks
int tvTitleMs=0;

// Interface options, for the program to set and save:
int tvSnap=1;         // a window dropped with the pointer on a screen edge takes that half
int tvMoreHandles=1;  // resize handles on both lower corners and three edges, or the
                      // bottom right corner only
int tvDlgResize=0;    // dialogs can be made bigger, their lists and fields growing

int TvTop()
{
	if(tvNZ==0)return -1;
	return tvZ[tvNZ-1];
}

void TvToFront(int id)
{
	int found=-1;
	for(int i=0;i<tvNZ;i++)
		if(tvZ[i]==id)found=i;
	if(found<0)return;
	for(int i=found;i<tvNZ-1;i++)
		tvZ[i]=tvZ[i+1];
	tvZ[tvNZ-1]=id;
	tvDirty=1;
}

// The windows open other than modal dialogs.
int TvOpenCount()
{
	int n=0;
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used&&!tvWin[i].modal)n++;
	return n;
}

// The smallest window number no other window has, or 0.
int TvFreeNum(int self)
{
	int found=0;
	for(int n=TV_MAXNUM;n>=1;n--)
	{
		int taken=0;
		for(int i=0;i<TV_MAXWIN;i++)
			if(tvWin[i].used)
				if((i!=self)&&(tvWin[i].num==n))taken=1;
		if(!taken)found=n;
	}
	return found;
}

// How a window number is shown: 1..9, then a, b, c.
int TvNumChar(int n)
{
	if(n>=10)return 'a'+n-10;
	return '0'+n;
}

int TvNew(int type, char* title, int x, int y, int w, int h, int flags)
{
	int id=-1;
	for(int i=TV_MAXWIN-1;i>=0;i--)
		if(!tvWin[i].used)id=i;
	if(id<0)return -1;
	// an ordinary window must leave the last slots to modal dialogs
	if(!(flags&WF_DIALOG))
		if(TvOpenCount()>=TV_MAXNUM)return -1;
	TWin& t=tvWin[id];
	t.used=1;
	t.type=type;
	t.flags=flags;
	t.modal=0;
	t.result=0;
	t.x=x;
	t.y=y;
	t.w=w;
	t.h=h;
	t.zoomed=0;
	t.snapped=0;
	t.mw=0;
	t.mh=0;
	t.focus=-1;
	t.a=0;
	t.b=0;
	t.c=0;
	t.d=0;
	t.e=0;
	t.f=0;
	StrCpy(&t.title[0],title,48);
	tvWinDirty[id]=0;
	// the smallest free number, 1..9 then a, b, c: a dialog gets one later if it
	// turns out not to be modal (TvNumberWindows)
	t.num=0;
	if(!(flags&WF_DIALOG))t.num=TvFreeNum(id);
	tvZ[tvNZ]=id;
	tvNZ++;
	tvDirty=1;
	return id;
}

// A window of size w*h in the middle of the desktop.
int TvNewCentered(int type, char* title, int w, int h, int flags)
{
	int x=(tvW-w)/2;
	int y=1+(tvH-2-h)/2;
	if(x<0)x=0;
	if(y<1)y=1;
	return TvNew(type,title,x,y,w,h,flags);
}

void TvClose(int id)
{
	if(id<0)return;
	if(!tvWin[id].used)return;
	TvAppClosed(id);
	if(comboCtl>=0)
		if(tvCtl[comboCtl].win==id)comboCtl=-1;
	for(int i=0;i<TV_MAXCTL;i++)
		if(tvCtl[i].used)
			if(tvCtl[i].win==id)tvCtl[i].used=0;
	int n=0;
	for(int i=0;i<tvNZ;i++)
	{
		if(tvZ[i]!=id)
		{
			tvZ[n]=tvZ[i];
			n++;
		}
	}
	tvNZ=n;
	tvWin[id].used=0;
	if(dragWin==id)
	{
		dragWin=-1;
		dragMode=0;
	}
	tvDirty=1;
}

int TvFocusable(int type)
{
	return (type!=C_LABEL)&&(type!=C_PROGRESS);
}

int TvAdd(int win, int type, int x, int y, int w, int h, char* text, int cmd)
{
	int id=-1;
	for(int i=TV_MAXCTL-1;i>=0;i--)
		if(!tvCtl[i].used)id=i;
	if(id<0)return -1;
	TCtl& c=tvCtl[id];
	c.used=1;
	c.win=win;
	c.type=type;
	c.x=x;
	c.y=y;
	c.w=w;
	c.h=h;
	c.val=0;
	c.top=0;
	c.cmd=cmd;
	c.isDefault=0;
	c.group=0;
	c.virt=0;
	c.count=0;
	c.hist=0;
	c.hpos=-1;
	c.anchor=0;
	StrCpy(&c.text[0],text,200);
	if(TvFocusable(type))
		if(tvWin[win].focus<0)tvWin[win].focus=id;
	return id;
}

// List items are stored in the control text, separated by '|'.
int TvItemCount(char* s)
{
	if(s[0]==0)return 0;
	int n=1;
	int i=0;
	while(s[i]!=0)
	{
		if(s[i]=='|')n++;
		i++;
	}
	return n;
}

void TvItemAt(char* s, int n, char* out, int max)
{
	int i=0;
	while(n>0)
	{
		if(s[i]==0)break;
		if(s[i]=='|')n--;
		i++;
	}
	int o=0;
	while(o<max-1)
	{
		if((s[i]==0)||(s[i]=='|'))break;
		out[o]=s[i];
		o++;
		i++;
	}
	out[o]=0;
}

int TvListCount(TCtl& c)
{
	// an input's drop-down list is its history
	if((c.type==C_INPUT)&&(c.hist>0))return tvHistN[c.hist-1];
	if(c.virt)return c.count;
	return TvItemCount(&c.text[0]);
}

// The text of item k of a list or combo box.
// ---------------------------------------------------------------- the window list

#define W_WINLIST 1000

int tvWlWin[TV_MAXWIN];   // the windows the list shows, front first
int tvWlN=0;

void TvWinListFill(int self)
{
	tvWlN=0;
	for(int z=tvNZ-1;z>=0;z--)
		if(tvZ[z]!=self)
		{
			tvWlWin[tvWlN]=tvZ[z];
			tvWlN++;
		}
}

void TvWinListItem(int i, char* out, int max)
{
	int w=tvWlWin[i];
	char* mark="";
	if(tvWinDirty[w])mark=" *";
	char num[4];
	num[0]=' ';
	num[1]=0;
	if(tvWin[w].num>0)num[0]=TvNumChar(tvWin[w].num);
	snprintf(out,max,"%s  %s%s",&num[0],&tvWin[w].title[0],mark);
}

void TvKeysItem(int r, char* out, int max);
void TvKeysDrawInfo(int win);

void TvCtlItem(int id, int k, char* out, int max)
{
	TCtl& c=tvCtl[id];
	if((c.type==C_INPUT)&&(c.hist>0))StrCpy(out,TvHistAt(c.hist,k),max);
	else if(tvWin[c.win].type==W_WINLIST)TvWinListItem(k,out,max);
	else if(tvWin[c.win].type==1001)TvKeysItem(k,out,max);
	else if(c.virt)TvAppListItem(c.win,id,k,out,max);
	else TvItemAt(&c.text[0],k,out,max);
}

// Tells the control's command that its value changed.
void TvChanged(int win, int id)
{
	tvDirty=1;
	if(tvCtl[id].cmd!=0)TvAppButton(win,id,tvCtl[id].cmd);
}

void TvSliderSet(int win, int id, int v)
{
	TCtl& c=tvCtl[id];
	if(v>c.count)v=c.count;
	if(v<0)v=0;
	if(v==c.val)return;
	c.val=v;
	TvChanged(win,id);
}

// The slider value for a click or drag at column mx.
int TvSliderAt(int win, int id, int mx)
{
	TCtl& c=tvCtl[id];
	int cells=c.w-1;
	if(cells<1)return 0;
	int p=mx-(tvWin[win].x+c.x);
	if(p<0)p=0;
	if(p>cells)p=cells;
	return (p*c.count+cells/2)/cells;
}

// ---------------------------------------------------------------- combo box drop-down


void TvComboBox(int& x, int& y, int& w, int& h)
{
	TCtl& c=tvCtl[comboCtl];
	TWin& t=tvWin[c.win];
	int rows=TvListCount(c);
	if(rows>TV_COMBOROWS)rows=TV_COMBOROWS;
	if(rows<1)rows=1;
	w=c.w;
	h=rows+2;
	x=t.x+c.x;
	y=t.y+c.y+1;
	if(y+h>tvH-1)y=t.y+c.y-h;
	if(y<1)y=1;
}

void TvComboOpen(int id)
{
	TCtl& c=tvCtl[id];
	comboSel=c.val;
	if(c.type==C_INPUT)
	{
		// an input's history, from the entry it shows or the newest
		if(TvListCount(c)==0)return;
		comboSel=c.hpos;
		if(comboSel<0)comboSel=0;
	}
	comboCtl=id;
	comboTop=0;
	tvDirty=1;
}

void TvComboClose(int pick)
{
	int id=comboCtl;
	comboCtl=-1;
	tvDirty=1;
	if(tvCtl[id].type==C_INPUT)
	{
		TCtl& c=tvCtl[id];
		if(pick)
			if((comboSel>=0)&&(comboSel<TvListCount(c)))
			{
				if(c.hpos==-1)StrCpy(&tvHistDraft[0],&c.text[0],200);
				c.hpos=comboSel;
				StrCpy(&c.text[0],TvHistAt(c.hist,comboSel),200);
				c.val=StrLen(&c.text[0]);
				c.top=0;
			}
		return;
	}
	if(pick)
		if(tvCtl[id].val!=comboSel)
		{
			tvCtl[id].val=comboSel;
			TvChanged(tvCtl[id].win,id);
		}
}

void TvComboClamp()
{
	TCtl& c=tvCtl[comboCtl];
	int n=TvListCount(c);
	int x;
	int y;
	int w;
	int h;
	TvComboBox(x,y,w,h);
	if(comboSel>=n)comboSel=n-1;
	if(comboSel<0)comboSel=0;
	if(comboSel<comboTop)comboTop=comboSel;
	if(comboSel>=comboTop+h-2)comboTop=comboSel-(h-2)+1;
}

void TvDrawCombo()
{
	if(comboCtl<0)return;
	int x;
	int y;
	int w;
	int h;
	TvComboBox(x,y,w,h);
	TvComboClamp();
	int n=TvListCount(tvCtl[comboCtl]);
	int rows=h-2;
	TvClip(0,0,tvW,tvH);
	TvShadow(x,y,w,h);
	TvFill(x,y,w,h,' ',A_LIST);
	TvFrame(x,y,w,h,0,A_LIST);
	char item[200];
	for(int j=0;j<rows;j++)
	{
		int k=comboTop+j;
		if(k<n)
		{
			int at=A_LIST;
			if(k==comboSel)
			{
				at=A_LIST_FOCUS;
				TvFill(x+1,y+1+j,w-2,1,' ',at);
			}
			TvCtlItem(comboCtl,k,&item[0],200);
			TvTextN(x+1,y+1+j,&item[0],at,w-2);
		}
	}
	if(n>rows)TvVBar(x+w-1,y+1,rows,comboTop,n-rows,A_SCROLL);
	tvCurX=-1;
}

void TvComboKey(int key)
{
	tvDirty=1;
	if((key==K_ESC)||(key==K_F4))
	{
		TvComboClose(0);
		return;
	}
	if((key==K_ENTER)||(key==' ')||(key==K_TAB))
	{
		TvComboClose(1);
		return;
	}
	int n=TvListCount(tvCtl[comboCtl]);
	if(key==K_UP)comboSel--;
	else if(key==K_DOWN)comboSel++;
	else if(key==K_PGUP)comboSel=comboSel-TV_COMBOROWS;
	else if(key==K_PGDN)comboSel=comboSel+TV_COMBOROWS;
	else if(key==K_HOME)comboSel=0;
	else if(key==K_END)comboSel=n-1;
	else if((key>' ')&&(key<127))
	{
		// the next item that starts with this letter
		char item[200];
		for(int s=1;s<=n;s++)
		{
			int k=(comboSel+s)%n;
			TvCtlItem(comboCtl,k,&item[0],200);
			if(LowerKey(item[0])==LowerKey(key))
			{
				comboSel=k;
				break;
			}
		}
	}
	TvComboClamp();
}

void TvComboMouse(int ev)
{
	int x;
	int y;
	int w;
	int h;
	TvComboBox(x,y,w,h);
	int n=TvListCount(tvCtl[comboCtl]);
	int rows=h-2;
	tvDirty=1;
	if(ev==EV_WHEEL)
	{
		comboSel=comboSel-evWheel;
		TvComboClamp();
		return;
	}
	int inRows=(evY>y)&&(evY<y+h-1);
	if((evX==x+w-1)&&inRows&&(n>rows))
	{
		if(ev==EV_MDOWN)
		{
			int hit=TvVBarHit(y+1,rows,comboTop,n-rows,evY);
			if(hit==0)comboSel--;
			if(hit==1)comboSel=comboSel-rows;
			if(hit==3)comboSel=comboSel+rows;
			if(hit==4)comboSel++;
			TvComboClamp();
		}
		return;
	}
	if(inRows&&(evX>x)&&(evX<x+w-1))
	{
		int k=comboTop+evY-y-1;
		if(k<n)
		{
			comboSel=k;
			if(ev==EV_MUP)TvComboClose(1);
		}
		return;
	}
	if(ev==EV_MDOWN)TvComboClose(0);
}

void TvDrawCtl(int id, TWin& t)
{
	TCtl& c=tvCtl[id];
	int x=t.x+c.x;
	int y=t.y+c.y;
	int focused=(t.focus==id)&&(TvTop()==c.win);
	if(c.type==C_LABEL)
	{
		TvHotText(x,y,&c.text[0],A_DLG,A_LABEL_HOT);
	}
	else if(c.type==C_BUTTON)
	{
		int pressed=(dragMode==3)&&(dragCtl==id)&&pressedInside;
		int at=A_BTN;
		if(c.isDefault)at=A_BTN_DEF;
		if(focused)at=A_BTN_FOCUS;
		int bx=x;
		if(pressed)bx=x+1;
		TvFill(bx,y,c.w,1,' ',at);
		TvHotText(bx+(c.w-HotLen(&c.text[0]))/2,y,&c.text[0],at,A_BTN_HOT);
		if(!pressed)
		{
			// the dark themes make index 0 a light text colour, so they shade with 8
			int sh=A_BTN_SHADOW;
			TvPut(x+c.w,y,G_LOWHALF,sh);
			for(int i=1;i<=c.w;i++)
				TvPut(x+i,y+1,G_UPHALF,sh);
		}
	}
	else if((c.type==C_CHECK)||(c.type==C_RADIO))
	{
		int at=A_CHECK;
		if(focused)at=A_CHECK_FOCUS;
		TvFill(x,y,c.w,1,' ',at);
		if(c.type==C_CHECK)
		{
			TvText(x+1,y,"[ ]",at);
			if(c.val)TvPut(x+2,y,'X',at);
		}
		else
		{
			TvText(x+1,y,"( )",at);
			if(c.val)TvPut(x+2,y,G_DOT,at);
		}
		TvHotText(x+5,y,&c.text[0],at,A_CHECK_HOT);
	}
	else if(c.type==C_INPUT)
	{
		// val and top are byte offsets, on character boundaries
		int len=StrLen(&c.text[0]);
		// one with a history keeps its last cell for the drop-down arrow
		int tw=c.w;
		if(c.hist>0)tw=c.w-1;
		if(c.val>len)c.val=len;
		if(c.val<c.top)c.top=c.val;
		while(TvColsBetween(&c.text[0],c.top,c.val)>tw-1)
			TvUtf8(&c.text[0],c.top);
		TvFill(x,y,tw,1,' ',A_INPUT);
		TvTextN(x,y,&c.text[c.top],A_INPUT,tw);
		if(c.top>0)TvPut(x,y,G_LEFT,A_INPUT_ARROW);
		if(c.hist>0)TvPut(x+c.w-1,y,G_DOWN,A_COMBO_ARROW);
		if(focused)
		{
			tvCurX=x+TvColsBetween(&c.text[0],c.top,c.val);
			tvCurY=y;
		}
	}
	else if(c.type==C_SLIDER)
	{
		int p=0;
		if(c.count>0)p=(c.val*(c.w-1)+c.count/2)/c.count;
		for(int i=0;i<c.w;i++)
		{
			if(i<p)TvPut(x+i,y,G_DHORZ,A_SLIDER);
			else TvPut(x+i,y,G_HORZ,A_SLIDER_TRACK);
		}
		int at=A_SLIDER;
		if(focused)at=A_SLIDER_FOCUS;
		TvPut(x+p,y,G_FULL,at);
	}
	else if(c.type==C_PROGRESS)
	{
		int fill=0;
		int pct=0;
		if(c.count>0)
		{
			fill=c.val*c.w/c.count;
			pct=c.val*100/c.count;
		}
		char s[8];
		snprintf(&s[0],8,"%i",pct);
		int l=StrLen(&s[0]);
		s[l]='%';
		s[l+1]=0;
		l++;
		int sx=(c.w-l)/2;
		for(int i=0;i<c.w;i++)
		{
			int at=A_DLG_PASSIVE;
			int ch=G_LIGHT;
			if(i<fill)
			{
				at=A_PROGRESS;
				ch=' ';
			}
			if((i>=sx)&&(i<sx+l))
			{
				ch=s[i-sx];
				if(i>=fill)at=A_DLG;
			}
			TvPut(x+i,y,ch,at);
		}
	}
	else if(c.type==C_COMBO)
	{
		char item[200];
		item[0]=0;
		if(c.val<TvListCount(c))TvCtlItem(id,c.val,&item[0],200);
		int at=A_INPUT;
		if(focused)at=A_LIST_FOCUS;
		TvFill(x,y,c.w-1,1,' ',at);
		TvTextN(x+1,y,&item[0],at,c.w-3);
		TvPut(x+c.w-1,y,G_DOWN,A_COMBO_ARROW);
	}
	else if(c.type==C_LIST)
	{
		int n=TvListCount(c);
		char item[256];
		int saveX1=clipX1;
		if(clipX1>x+c.w-1)clipX1=x+c.w-1;
		if(c.val<c.top)c.top=c.val;
		if(c.val>=c.top+c.h)c.top=c.val-c.h+1;
		for(int j=0;j<c.h;j++)
		{
			int at=A_LIST;
			int k=c.top+j;
			if(k==c.val)
			{
				at=A_LIST_SEL;
				if(focused)at=A_LIST_FOCUS;
			}
			TvFill(x,y+j,c.w-1,1,' ',at);
			if(k<n)
			{
				TvCtlItem(id,k,&item[0],256);
				TvText(x+1,y+j,&item[0],at);
			}
		}
		clipX1=saveX1;
		int mx=n-c.h;
		if(mx<0)mx=0;
		TvVBar(x+c.w-1,y,c.h,c.top,mx,A_SCROLL);
	}
}

// Resize handles: both lower corners, an arm up and an arm along, and the middle
// of the left, right and bottom edges, in single lines over the frame. Along the
// bottom 3 cells (1 below 7), up the sides 2 (1 below 7).
int TvHandleLen(int n)
{
	if(n<7)return 1;
	return 3;
}

int TvHandleHigh(int h)
{
	if(h<7)return 1;
	return 2;
}

// The first row of the side handles, or -1 where they would touch a corner.
int TvSideHandleY(int h, int n)
{
	int s=(h-n)/2;
	if(s<2)return -1;
	if(s+n>=h-n)return -1;
	return s;
}

// A window that can be resized: an ordinary one, or a dialog with tvDlgResize.
int TvCanResize(int id)
{
	TWin& t=tvWin[id];
	if(t.flags&WF_RESIZE)return 1;
	if(tvDlgResize&&(t.flags&WF_DIALOG))return 1;
	return 0;
}

void TvResizeHandles(int id, int at)
{
	TWin& t=tvWin[id];
	if(!tvMoreHandles)
	{
		TvPut(t.x+t.w-1,t.y+t.h-1,G_BR,at);
		TvPut(t.x+t.w-2,t.y+t.h-1,G_HORZ,at);
		return;
	}
	int x0=t.x;
	int x1=t.x+t.w-1;
	int y1=t.y+t.h-1;
	int ah=TvHandleLen(t.w);
	int av=TvHandleHigh(t.h);
	TvPut(x0,y1,G_BL,at);
	TvPut(x1,y1,G_BR,at);
	for(int i=1;i<ah;i++)
	{
		TvPut(x0+i,y1,G_HORZ,at);
		TvPut(x1-i,y1,G_HORZ,at);
	}
	for(int j=1;j<av;j++)
	{
		TvPut(x0,y1-j,G_VERT,at);
		TvPut(x1,y1-j,G_VERT,at);
	}
	int sx=(t.w-ah)/2;
	for(int i=0;i<ah;i++)
		TvPut(t.x+sx+i,y1,G_HORZ,at);
	int sy=TvSideHandleY(t.h,av);
	if(sy<0)return;
	for(int j=0;j<av;j++)
	{
		TvPut(x0,t.y+sy+j,G_VERT,at);
		TvPut(x1,t.y+sy+j,G_VERT,at);
	}
}

// The edges a handle at rx,ry in window win moves: 1 left, 2 right, 4 bottom,
// added up; 0 if there is no handle there.
int TvResizePart(int win, int rx, int ry)
{
	TWin& t=tvWin[win];
	if(!TvCanResize(win))return 0;
	if(!tvMoreHandles)
	{
		if((ry==t.h-1)&&(rx>=t.w-2)&&(rx<t.w))return 6;
		return 0;
	}
	int ah=TvHandleLen(t.w);
	int av=TvHandleHigh(t.h);
	if(ry==t.h-1)
	{
		if((rx>=0)&&(rx<ah))return 5;
		if((rx>=t.w-ah)&&(rx<t.w))return 6;
		int sx=(t.w-ah)/2;
		if((rx>=sx)&&(rx<sx+ah))return 4;
		return 0;
	}
	if((ry<1)||(ry>=t.h))return 0;
	int side=0;
	if(rx==0)side=1;
	if(rx==t.w-1)side=2;
	if(side==0)return 0;
	if(ry>=t.h-av)return side+4;
	int sy=TvSideHandleY(t.h,av);
	if((sy>=0)&&(ry>=sy)&&(ry<sy+av))return side;
	return 0;
}

void TvDrawWin(int id)
{
	TWin& t=tvWin[id];
	int active=(TvTop()==id);
	int dialog=t.flags&WF_DIALOG;
	int bg=A_WIN;
	int fr=A_WIN_FRAME;
	int pas=A_WIN_PASSIVE;
	int icon=A_WIN_ICON;
	if(dialog)
	{
		bg=A_DLG;
		fr=A_DLG_FRAME;
		pas=A_DLG_PASSIVE;
		icon=A_DLG_ICON;
	}
	if(t.flags&WF_HELP)
	{
		bg=A_HELP;
		fr=A_HELP_FRAME;
		pas=A_HELP_PASSIVE;
		icon=A_HELP_ICON;
	}
	TvClip(0,1,tvW,tvH-1);
	TvShadow(t.x,t.y,t.w,t.h);
	TvFill(t.x,t.y,t.w,t.h,' ',bg);
	int at=pas;
	if(active)at=fr;
	int dragging=(dragWin==id)&&((dragMode==1)||(dragMode==2));
	if(dragging)at=icon;
	TvFrame(t.x,t.y,t.w,t.h,active&&!dragging,at);
	// title
	int tl=TvCols(&t.title[0]);
	if(tl>t.w-16)tl=t.w-16;
	if(tl>0)
	{
		int tx=t.x+(t.w-tl-2)/2;
		TvPut(tx,t.y,' ',at);
		int e=TvTextN(tx+1,t.y,&t.title[0],at,tl);
		TvPut(e,t.y,' ',at);
	}
	if(active&&!dragging)
	{
		// a pressed box shows a sun until the button is released, in its own
		// colour, as in Turbo Vision
		int boxCh=G_BOX;
		int zoomCh=G_ZOOM;
		int boxAt=icon;
		int zoomAt=boxAt;
		if((dragMode==7)&&(dragWin==id)&&pressedInside)
		{
			if(dragCtl==1)boxCh=G_SUN;
			if(dragCtl==2)zoomCh=G_SUN;
		}
		TvPut(t.x+2,t.y,'[',at);
		TvPut(t.x+3,t.y,boxCh,boxAt);
		TvPut(t.x+4,t.y,']',at);
		if(t.flags&WF_RESIZE)
		{
			TvPut(t.x+t.w-5,t.y,'[',at);
			TvPut(t.x+t.w-4,t.y,zoomCh,zoomAt);
			TvPut(t.x+t.w-3,t.y,']',at);
		}
		if(TvCanResize(id))TvResizeHandles(id,icon);
	}
	if((t.num>0)&&(t.w>12))
		TvPut(t.x+t.w-7,t.y,TvNumChar(t.num),at);
	TvClip(t.x+1,t.y+1,t.x+t.w-1,t.y+t.h-1);
	if(clipY0<1)clipY0=1;
	if(clipY1>tvH-1)clipY1=tvH-1;
	int cx0=clipX0;
	int cy0=clipY0;
	int cx1=clipX1;
	int cy1=clipY1;
	TvAppDraw(id);
	if(t.type==1001)TvKeysDrawInfo(id);
	for(int i=0;i<TV_MAXCTL;i++)
	{
		if(tvCtl[i].used)
			if(tvCtl[i].win==id)
			{
				clipX0=cx0;
				clipY0=cy0;
				clipX1=cx1;
				clipY1=cy1;
				TvDrawCtl(i,t);
			}
	}
}

// ---------------------------------------------------------------- menus and status line

#define TV_MAXMENU 24
#define TV_MAXITEM 192
#define TV_MAXSTATUS 96

struct TMenu
{
	char title[16];
	int first;
	int count;
	int popup;  // 1 a context menu, 2 a submenu; neither is on the menu bar
};

struct TItem
{
	char text[32];
	char hint[12];
	int cmd;
	int key;
	int sub;    // the submenu this item opens, or -1
};

struct TStatus
{
	char text[24];
	int cmd;
	int key;
	int ctx;   // where it shows: a window type, a TV_ST_* context, or what TvAppStatus names
	int byMap; // the key comes from the keyboard map (TvStatusCmd), text is the label
};

// Status line contexts. Items added after TvStatusFor(ctx) show only while the front
// window's context is ctx; that is TvAppStatus(win), by default the window type, or
// TV_ST_DIALOG for a modal dialog.
#define TV_ST_ALL -1     // everywhere, but in modal dialogs that have items of their own
#define TV_ST_DESK -2    // no window open
#define TV_ST_DIALOG -3  // a modal dialog
#define TV_ST_OTHER -4   // any context that has no items of its own
int tvStatusFor=TV_ST_ALL;
int tvStCtx=TV_ST_DESK; // the context the status line shows, from TvStatusUpdate
int tvStOwn=0;          // that context has items of its own

// ---------------------------------------------------------------- keyboard map
// The keys of a program's commands, which the user can change in TvKeysDialog and
// which are kept in a file (TvKeysFile). A command belongs to a context, as status
// line items do: TV_ST_ALL for everywhere, or a window type, or a context that
// TvAppStatus names. A key is looked for in the front window's context first, then
// in its parent context (TvKeyContext) and so on up to TV_ST_ALL, so the same key
// can do different things in different windows. Menu hints and TvStatusCmd items
// show the keys as they are now. Keys the map does not hold (arrows, Enter, Esc,
// typing) stay with the window.
//
// A key here is a chord: the key code of evKey, with TV_KSHIFT, TV_KALT, TV_KCTRL
// added for cursor and function keys (Shift+F4 is K_F4+TV_KSHIFT). Letters are
// taken as lower case, as Alt+letter (K_ALT+'x') already is; Ctrl+letter is its
// control code (Ctrl+F is 6).

#define TV_KSHIFT 65536
#define TV_KALT 131072
#define TV_KCTRL 262144
#define TV_MAXKC 160
#define TV_MAXKX 24
#define CM_KEYS 40      // opens TvKeysDialog

struct TKeyCmd
{
	char name[32];
	int ctx;
	int cmd;
	int key[3];
	int def[3];
};

struct TKeyCtx
{
	int ctx;
	int parent;
	char name[32];
};

TKeyCmd tvKc[TV_MAXKC];
int tvNKc=0;
TKeyCtx tvKx[TV_MAXKX];
int tvNKx=0;
char tvKeysPath[200];
int tvKeysPathSet=0;
int tvCapWin=-1;   // the window waiting for a key in TvKeysDialog, or -1
int tvCapKey=0;    // the key it got
int tvCapMsg=-1;   // its label for a key it cannot take

int TvChordOf(int key, int mod)
{
	if(key==K_BTAB)return key;
	if((key>=1000)&&(key<2000))return key+(mod&7)*TV_KSHIFT;
	if((key>='A')&&(key<='Z'))return key+32;
	return key;
}

int TvKxFind(int ctx)
{
	for(int i=0;i<tvNKx;i++)
		if(tvKx[i].ctx==ctx)return i;
	return -1;
}

// Names a context for the keys dialog; keys not found in it are looked for in
// parent. TV_ST_ALL is "Everywhere" unless named otherwise.
void TvKeyContext(int ctx, int parent, char* name)
{
	int i=TvKxFind(ctx);
	if(i<0)
	{
		if(tvNKx>=TV_MAXKX)return;
		i=tvNKx;
		tvNKx++;
	}
	tvKx[i].ctx=ctx;
	tvKx[i].parent=parent;
	StrCpy(&tvKx[i].name[0],name,32);
}

void TvKeysStart()
{
	if(tvNKx==0)TvKeyContext(TV_ST_ALL,TV_ST_ALL,"Everywhere");
}

int TvKeyParent(int ctx)
{
	if(ctx==TV_ST_ALL)return TV_ST_ALL;
	int i=TvKxFind(ctx);
	if(i<0)return TV_ST_ALL;
	return tvKx[i].parent;
}

// 1 if context a is b or one that b falls back to.
int TvKeyUnder(int a, int b)
{
	int c=b;
	for(int n=0;n<8;n++)
	{
		if(c==a)return 1;
		if(c==TV_ST_ALL)return 0;
		c=TvKeyParent(c);
	}
	return 0;
}

// Adds a command to the map with up to three default keys (0 for none) and returns
// its number. name is what the keys dialog shows.
int TvKeyCmd(int ctx, int cmd, char* name, int k1, int k2, int k3)
{
	TvKeysStart();
	if(tvNKc>=TV_MAXKC)return -1;
	TKeyCmd& c=tvKc[tvNKc];
	StrCpy(&c.name[0],name,32);
	c.ctx=ctx;
	c.cmd=cmd;
	c.def[0]=k1;
	c.def[1]=k2;
	c.def[2]=k3;
	for(int k=0;k<3;k++)
		c.key[k]=c.def[k];
	tvNKc++;
	return tvNKc-1;
}

// The command whose key chord is in context ctx or the ones it falls back to, or -1.
int TvKeyFind(int ctx, int chord)
{
	if(chord==0)return -1;
	int c=ctx;
	for(int n=0;n<8;n++)
	{
		for(int i=0;i<tvNKc;i++)
			if(tvKc[i].ctx==c)
				for(int k=0;k<3;k++)
					if(tvKc[i].key[k]==chord)return i;
		if(c==TV_ST_ALL)return -1;
		c=TvKeyParent(c);
	}
	return -1;
}

// The first key of command cmd as seen from context ctx, or else its first key
// anywhere, or 0.
int TvKeyFor(int cmd, int ctx)
{
	int c=ctx;
	for(int n=0;n<8;n++)
	{
		for(int i=0;i<tvNKc;i++)
			if((tvKc[i].ctx==c)&&(tvKc[i].cmd==cmd))
				for(int k=0;k<3;k++)
					if(tvKc[i].key[k]!=0)return tvKc[i].key[k];
		if(c==TV_ST_ALL)break;
		c=TvKeyParent(c);
	}
	for(int i=0;i<tvNKc;i++)
		if(tvKc[i].cmd==cmd)
			for(int k=0;k<3;k++)
				if(tvKc[i].key[k]!=0)return tvKc[i].key[k];
	return 0;
}

// 1 if command cmd is in the map at all.
int TvKeyMapped(int cmd)
{
	for(int i=0;i<tvNKc;i++)
		if(tvKc[i].cmd==cmd)return 1;
	return 0;
}

// The context of the front window, for the map.
int TvKeyCtxNow()
{
	int top=TvTop();
	if(top<0)return TV_ST_DESK;
	return TvAppStatus(top);
}

int TvKAdd(char* out, int o, int max, char* s)
{
	int i=0;
	while((s[i]!=0)&&(o<max-1))
	{
		out[o]=s[i];
		o++;
		i++;
	}
	out[o]=0;
	return o;
}

// The name of a key without modifiers, as "F5", "PgDn", "Ctrl+F" or "+".
void TvKeyBase(int k, char* out, int max)
{
	out[0]=0;
	char* s="";
	if(k==K_TAB)s="Tab";
	else if(k==K_ENTER)s="Enter";
	else if(k==K_ESC)s="Esc";
	else if(k==' ')s="Space";
	else if(k==K_BACKSPACE)s="Bksp";
	else if(k==K_UP)s="Up";
	else if(k==K_DOWN)s="Down";
	else if(k==K_LEFT)s="Left";
	else if(k==K_RIGHT)s="Right";
	else if(k==K_HOME)s="Home";
	else if(k==K_END)s="End";
	else if(k==K_PGUP)s="PgUp";
	else if(k==K_PGDN)s="PgDn";
	else if(k==K_INS)s="Ins";
	else if(k==K_DEL)s="Del";
	else if(k==K_BTAB)s="Shift+Tab";
	else if(k==K_MENU)s="Menu";
	else if(k==K_KPADD)s="Keypad+";
	else if(k==K_KPSUB)s="Keypad-";
	else if(k==K_KPMUL)s="Keypad*";
	else if((k>=K_F1)&&(k<=K_F12))
	{
		snprintf(out,max,"F%d",k-K_F1+1);
		return;
	}
	else if((k>=1)&&(k<=26))
	{
		snprintf(out,max,"Ctrl+%c",'A'+k-1);
		return;
	}
	else if((k>='a')&&(k<='z'))
	{
		snprintf(out,max,"%c",k-32);
		return;
	}
	else if((k>32)&&(k<127))
	{
		snprintf(out,max,"%c",k);
		return;
	}
	TvKAdd(out,0,max,s);
}

// The name of a key chord, as "Shift+F6" or "Alt+Q"; empty for 0.
void TvKeyName(int chord, char* out, int max)
{
	out[0]=0;
	if(chord<=0)return;
	int mod=chord/TV_KSHIFT;
	int k=chord%TV_KSHIFT;
	int o=0;
	if(mod&MOD_CTRL)o=TvKAdd(out,o,max,"Ctrl+");
	if(mod&MOD_ALT)o=TvKAdd(out,o,max,"Alt+");
	if(mod&MOD_SHIFT)o=TvKAdd(out,o,max,"Shift+");
	if(k>=K_ALT)
	{
		o=TvKAdd(out,o,max,"Alt+");
		k=k-K_ALT;
	}
	char b[24];
	TvKeyBase(k,&b[0],24);
	TvKAdd(out,o,max,&b[0]);
}

int TvKStarts(char* s, char* p)
{
	int i=0;
	while(p[i]!=0)
	{
		if(s[i]!=p[i])return 0;
		i++;
	}
	return 1;
}

int TvKSame(char* a, char* b)
{
	int i=0;
	while((a[i]!=0)&&(a[i]==b[i]))i++;
	return a[i]==b[i];
}

// The chord a name stands for, as TvKeyName writes it, or -1.
int TvKeyParse(char* s)
{
	int mod=0;
	int i=0;
	for(int n=0;n<3;n++)
	{
		if(TvKStarts(&s[i],"Ctrl+")&&(s[i+5]!=0))
		{
			mod=mod|MOD_CTRL;
			i=i+5;
		}
		else if(TvKStarts(&s[i],"Alt+")&&(s[i+4]!=0))
		{
			mod=mod|MOD_ALT;
			i=i+4;
		}
		else if(TvKStarts(&s[i],"Shift+")&&(s[i+6]!=0))
		{
			if(!TvKSame(&s[i],"Shift+Tab"))
			{
				mod=mod|MOD_SHIFT;
				i=i+6;
			}
		}
	}
	char b[24];
	int base=-1;
	for(int k=1;k<1200;k++)
	{
		if((k==128)&&(base<0))k=1000;
		TvKeyBase(k,&b[0],24);
		if(b[0]!=0)
			if(TvKSame(&b[0],&s[i]))
			{
				base=k;
				break;
			}
	}
	if(base<0)return -1;
	if((base>=1000)&&(base<2000))
	{
		if(base==K_BTAB)return base;
		return base+mod*TV_KSHIFT;
	}
	if(base==K_TAB)
		if(mod&MOD_SHIFT)return K_BTAB;
	if(mod&MOD_CTRL)
	{
		if((base>='a')&&(base<='z'))base=base-'a'+1;
		else return -1;
	}
	if(mod&MOD_ALT)return K_ALT+base;
	return base;
}

// How key slot k of command i clashes with another command j: 1 the same key in
// the same context, 2 the same key in a context one falls back to (the nearer one
// wins there), 0 none.
int TvKeyClash(int i, int k, int& j)
{
	int chord=tvKc[i].key[k];
	j=-1;
	if(chord==0)return 0;
	int found=0;
	for(int o=0;o<tvNKc;o++)
	{
		if(o==i)continue;
		for(int q=0;q<3;q++)
			if(tvKc[o].key[q]==chord)
			{
				if(tvKc[o].ctx==tvKc[i].ctx)
				{
					j=o;
					return 1;
				}
				if(TvKeyUnder(tvKc[o].ctx,tvKc[i].ctx)||TvKeyUnder(tvKc[i].ctx,tvKc[o].ctx))
					if(!found)
					{
						j=o;
						found=2;
					}
			}
	}
	return found;
}

// Keys in a file, one changed command a line: "Context/Command = Key, Key"; an
// empty right side takes the keys away. Only the commands whose keys differ from
// the defaults are written.
void TvKeysLoad()
{
	char* buf=malloc(16384);
	int n=fs_load(&tvKeysPath[0],buf,16383);
	if(n<=0)
	{
		free(buf);
		return;
	}
	buf[n]=0;
	int i=0;
	while(buf[i]!=0)
	{
		char line[200];
		int o=0;
		while((buf[i]!=0)&&(buf[i]!=10))
		{
			if((o<199)&&(buf[i]!=13))
			{
				line[o]=buf[i];
				o++;
			}
			i++;
		}
		line[o]=0;
		if(buf[i]==10)i++;
		// split at '/' and " = "
		int sl=-1;
		int eq=-1;
		for(int p=0;p<o;p++)
		{
			if((sl<0)&&(line[p]=='/'))sl=p;
			if((eq<0)&&(sl>=0)&&(line[p]=='=')&&(p>0)&&(line[p-1]==' '))eq=p;
		}
		if((sl<0)||(eq<0))continue;
		line[sl]=0;
		line[eq-1]=0;
		int ci=-1;
		for(int x=0;x<tvNKx;x++)
			if(TvKSame(&tvKx[x].name[0],&line[0]))ci=x;
		if(ci<0)continue;
		int e=-1;
		for(int x=0;x<tvNKc;x++)
			if(tvKc[x].ctx==tvKx[ci].ctx)
				if(TvKSame(&tvKc[x].name[0],&line[sl+1]))e=x;
		if(e<0)continue;
		for(int k=0;k<3;k++)
			tvKc[e].key[k]=0;
		int p=eq+1;
		int k=0;
		while((line[p]!=0)&&(k<3))
		{
			while(line[p]==' ')p++;
			char name[32];
			int q=0;
			// a name ends at ", " so that "Alt+," and "," stay whole
			while((line[p]!=0)&&(q<31))
			{
				if((line[p]==',')&&(line[p+1]==' '))break;
				name[q]=line[p];
				q++;
				p++;
			}
			name[q]=0;
			if(line[p]==',')p++;
			if(q==0)break;
			int c=TvKeyParse(&name[0]);
			if(c>0)
			{
				tvKc[e].key[k]=c;
				k++;
			}
		}
	}
	free(buf);
}

void TvKeysSave()
{
	if(!tvKeysPathSet)return;
	char* buf=malloc(16384);
	int o=0;
	for(int i=0;i<tvNKc;i++)
	{
		int same=1;
		for(int k=0;k<3;k++)
			if(tvKc[i].key[k]!=tvKc[i].def[k])same=0;
		if(same)continue;
		int x=TvKxFind(tvKc[i].ctx);
		if(x<0)continue;
		if(o>16000)break;
		o=TvKAdd(buf,o,16384,&tvKx[x].name[0]);
		o=TvKAdd(buf,o,16384,"/");
		o=TvKAdd(buf,o,16384,&tvKc[i].name[0]);
		o=TvKAdd(buf,o,16384," =");
		int first=1;
		for(int k=0;k<3;k++)
			if(tvKc[i].key[k]!=0)
			{
				char nm[32];
				TvKeyName(tvKc[i].key[k],&nm[0],32);
				if(first)o=TvKAdd(buf,o,16384," ");
				else o=TvKAdd(buf,o,16384,", ");
				o=TvKAdd(buf,o,16384,&nm[0]);
				first=0;
			}
		o=TvKAdd(buf,o,16384,"\n");
	}
	if(fs_save_begin(&tvKeysPath[0]))
	{
		int ok=fs_save_write(buf,o);
		fs_save_end(ok);
	}
	free(buf);
}

// Names the file that keeps the user's keys and reads it. Call it after the
// commands are in the map.
void TvKeysFile(char* path)
{
	StrCpy(&tvKeysPath[0],path,200);
	tvKeysPathSet=1;
	TvKeysLoad();
}


TMenu tvMenu[TV_MAXMENU];
TItem tvItem[TV_MAXITEM];
TStatus tvStatus[TV_MAXSTATUS];
int tvNMenu=0;
int tvNItem=0;
int tvNStatus=0;
int menuOpen=-1;
int menuSel=0;
int popX=0;          // where the open context menu is
int popY=0;
int popArmed=0;      // the mouse has moved or pressed in the open context menu
int menuSub=-1;      // the open submenu of the open menu, or -1
int subSel=0;
int subX=0;          // where the open submenu is
int subY=0;
int tvDeskPopup=-1;  // the context menu for a right click on the desktop, or -1
int tvClockSec=-1;

// Past TV_MAXMENU menus or TV_MAXITEM items the rest are left out, with a word on
// stderr, rather than written over what follows.
void TvMenuAdd(char* title)
{
	if(tvNMenu>=TV_MAXMENU)
	{
		fputs("tv.h: too many menus, raise TV_MAXMENU\n",stderr);
		return;
	}
	TMenu& m=tvMenu[tvNMenu];
	StrCpy(&m.title[0],title,16);
	m.first=tvNItem;
	m.count=0;
	m.popup=0;
	tvNMenu++;
}

// Starts a context menu, filled with TvMenuItem like the others. Add these after
// the menu bar's menus. Returns its number for TvOpenPopup.
int TvPopupAdd()
{
	TvMenuAdd("");
	tvMenu[tvNMenu-1].popup=1;
	return tvNMenu-1;
}

void TvMenuItem(char* text, char* hint, int cmd, int key)
{
	if(tvNItem>=TV_MAXITEM)
	{
		fputs("tv.h: too many menu items, raise TV_MAXITEM\n",stderr);
		return;
	}
	TItem& it=tvItem[tvNItem];
	StrCpy(&it.text[0],text,32);
	StrCpy(&it.hint[0],hint,12);
	it.cmd=cmd;
	it.key=key;
	it.sub=-1;
	tvNItem++;
	tvMenu[tvNMenu-1].count++;
}

// Adds an item that opens a submenu, marked with an arrow, and returns the item's
// number for TvSubmenuAdd. Enter, Right, its hot key or a click opens the submenu;
// Left or Esc goes back.
int TvMenuSub(char* text)
{
	TvMenuItem(text,"",0,0);
	return tvNItem-1;
}

// Starts the submenu of item (from TvMenuSub), filled with TvMenuItem like the
// others. Add these after the menu bar's menus, as context menus are. Several items
// may open the same submenu: TvSubmenuShare(item, sub).
int TvSubmenuAdd(int item)
{
	TvMenuAdd("");
	tvMenu[tvNMenu-1].popup=2;
	tvItem[item].sub=tvNMenu-1;
	return tvNMenu-1;
}

void TvSubmenuShare(int item, int sub)
{
	tvItem[item].sub=sub;
}

void TvMenuLine()
{
	TvMenuItem("","",0,0);
}

// The Windows menu: one item per open window, filled anew each time it opens.
int tvWinMenu=-1;
int tvWinMenuSel=0;

// Adds the Windows menu to the menu bar, with this title. Picking an item brings
// that window to the front.
void TvWindowsMenu(char* title)
{
	TvMenuAdd(title);
	tvWinMenu=tvNMenu-1;
	for(int i=0;i<TV_MAXWIN;i++)
		TvMenuItem("","",0,0);
}

// One Windows menu item for window w: "~N~ title *", with Alt+N as the hint.
void TvWinMenuSet(int k, int w)
{
	TItem& it=tvItem[tvMenu[tvWinMenu].first+k];
	TWin& t=tvWin[w];
	// the end of a long title, which holds the file name; tildes are doubled
	char ti[64];
	int n=0;
	int len=StrLen(&t.title[0]);
	int from=0;
	if(len>24)
	{
		from=len-21;
		StrCpy(&ti[0],"...",4);
		n=3;
	}
	for(int i=from;i<len;i++)
	{
		if(t.title[i]=='~')
		{
			ti[n]='~';
			n++;
		}
		ti[n]=t.title[i];
		n++;
	}
	ti[n]=0;
	char* mark="";
	if(tvWinDirty[w])mark=" *";
	if(t.num>0)
	{
		snprintf(&it.text[0],32,"~%c~ %s%s",TvNumChar(t.num),&ti[0],mark);
		it.hint[0]=0;
		if(t.num<=9)snprintf(&it.hint[0],12,"Alt+%d",t.num);
	}
	else
	{
		snprintf(&it.text[0],32,"  %s%s",&ti[0],mark);
		it.hint[0]=0;
	}
	it.cmd=CM_WINGO+w;
	it.key=0;
	it.sub=-1;
}

// Fills the Windows menu: numbered windows by number, then the others, and the
// front window highlighted.
void TvWinMenuFill()
{
	TMenu& m=tvMenu[tvWinMenu];
	int top=TvTop();
	int k=0;
	tvWinMenuSel=0;
	for(int pass=0;pass<2;pass++)
		for(int key=0;key<=TV_MAXWIN;key++)
			for(int w=0;w<TV_MAXWIN;w++)
				if(tvWin[w].used)
				{
					int want=0;
					if((pass==0)&&(tvWin[w].num==key)&&(key>0))want=1;
					if((pass==1)&&(tvWin[w].num==0)&&(w==key)&&!tvWin[w].modal)want=1;
					if(want)
					{
						if(w==top)tvWinMenuSel=k;
						TvWinMenuSet(k,w);
						k++;
					}
				}
	if(k==0)
	{
		TItem& it=tvItem[m.first];
		StrCpy(&it.text[0],"  (no windows)",32);
		it.hint[0]=0;
		it.cmd=0;
		it.key=0;
		it.sub=-1;
		k=1;
	}
	m.count=k;
}

// 1, with why filled in, if the desktop keeps the key for itself.
int TvKeyReserved(int chord, char* why, int max)
{
	why[0]=0;
	if(chord==K_ESC)snprintf(why,max,"Esc closes dialogs and menus");
	else if(chord==tvMenuKey)
	{
		char nm[32];
		TvKeyName(tvMenuKey,&nm[0],32);
		snprintf(why,max,"%s opens the menus",&nm[0]);
	}
	else if((chord==K_F10+TV_KSHIFT)||(chord==K_MENU))snprintf(why,max,"it opens the context menu");
	else if((chord>K_ALT+'0')&&(chord<=K_ALT+'9'))snprintf(why,max,"Alt+1..9 go to the windows");
	else if((chord>K_ALT)&&(chord<K_ALT+128))
	{
		for(int i=0;i<tvNMenu;i++)
			if(!tvMenu[i].popup)
				if(HotChar(&tvMenu[i].title[0])==chord-K_ALT)
				{
					char t[24];
					int o=0;
					int j=0;
					while((tvMenu[i].title[j]!=0)&&(o<23))
					{
						if(tvMenu[i].title[j]!='~')
						{
							t[o]=tvMenu[i].title[j];
							o++;
						}
						j++;
					}
					t[o]=0;
					snprintf(why,max,"it opens the %s menu",&t[0]);
					return 1;
				}
	}
	return why[0]!=0;
}

void TvStatusAdd(char* text, int cmd, int key)
{
	if(tvNStatus>=TV_MAXSTATUS)return;
	TStatus& s=tvStatus[tvNStatus];
	StrCpy(&s.text[0],text,24);
	s.cmd=cmd;
	s.key=key;
	s.ctx=tvStatusFor;
	s.byMap=0;
	tvNStatus++;
}

// A status line item for a command of the keyboard map: its key as the map has it
// now, then label. It does not show while the command has no key.
void TvStatusCmd(char* label, int cmd)
{
	TvStatusAdd(label,cmd,0);
	tvStatus[tvNStatus-1].byMap=1;
}

// The text status line item i shows now.
void TvStatusText(int i, char* out, int max)
{
	TStatus& s=tvStatus[i];
	if(!s.byMap)
	{
		StrCpy(out,&s.text[0],max);
		return;
	}
	out[0]=0;
	int k=TvKeyFor(s.cmd,tvStCtx);
	if(k==0)return;
	char nm[32];
	TvKeyName(k,&nm[0],32);
	snprintf(out,max,"~%s~ %s",&nm[0],&s.text[0]);
}

// The context of the status line items added from now on (TV_ST_ALL at the start).
// An item with a command sends it when clicked, and its key sends it everywhere, as
// a menu item's does. An item with no command names a key of the window: the key
// goes to the window as usual, and a click on the item sends it there.
void TvStatusFor(int ctx)
{
	tvStatusFor=ctx;
}

void TvStatusUpdate()
{
	int top=TvTop();
	tvStCtx=TV_ST_DESK;
	if(top>=0)tvStCtx=TvAppStatus(top);
	tvStOwn=0;
	for(int i=0;i<tvNStatus;i++)
		if(tvStatus[i].ctx==tvStCtx)tvStOwn=1;
}

int TvStatusShown(int i);

// The space between status line items: two, or one when they do not fit so.
int TvStatusGap()
{
	int n=0;
	int w=1;
	for(int i=0;i<tvNStatus;i++)
		if(TvStatusShown(i))
		{
			char t[64];
			TvStatusText(i,&t[0],64);
			w=w+HotLen(&t[0]);
			n++;
		}
	if(w+2*(n-1)>tvW)return 1;
	return 2;
}

// 1 if status line item i shows now (after TvStatusUpdate).
int TvStatusShown(int i)
{
	int c=tvStatus[i].ctx;
	int show=0;
	if(c==tvStCtx)show=1;
	else if((tvStCtx==TV_ST_DIALOG)&&tvStOwn)show=0;
	else if(c==TV_ST_ALL)show=1;
	else if((c==TV_ST_OTHER)&&!tvStOwn)show=1;
	// the key map last: looking a command up there is the slow part
	if(show&&tvStatus[i].byMap)show=(TvKeyFor(tvStatus[i].cmd,tvStCtx)!=0);
	return show;
}

// The hint menu item i shows: its own, or the key of its command in the keyboard map
// as seen from the front window.
void TvItemHint(int i, char* out, int max)
{
	TItem& it=tvItem[i];
	if((it.hint[0]!=0)||(it.cmd==0)||(it.sub>=0))
	{
		StrCpy(out,&it.hint[0],max);
		return;
	}
	TvKeyName(TvKeyFor(it.cmd,TvKeyCtxNow()),out,max);
}

int TvMenuX(int n)
{
	int x=1;
	for(int i=0;i<n;i++)
		x=x+HotLen(&tvMenu[i].title[0])+2;
	return x;
}

void TvMenuBox(int n, int& x, int& y, int& w, int& h)
{
	int wid=10;
	TMenu& m=tvMenu[n];
	for(int i=0;i<m.count;i++)
	{
		TItem& it=tvItem[m.first+i];
		char hint[32];
		TvItemHint(m.first+i,&hint[0],32);
		int l=HotLen(&it.text[0])+StrLen(&hint[0])+6;
		if(l>wid)wid=l;
	}
	x=TvMenuX(n)-1;
	y=1;
	w=wid;
	h=m.count+2;
	if(m.popup)
	{
		x=popX;
		y=popY;
		if(m.popup==2)
		{
			x=subX;
			y=subY;
		}
		// room for the shadow above the status line
		if(y+h>tvH-2)y=tvH-2-h;
		if(y<1)y=1;
	}
	if(x+w>tvW)x=tvW-w;
	if(x<0)x=0;
}

int TvBarCount();

// The window with number n, or -1.
int TvNumWin(int n)
{
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used)
			if(tvWin[i].num==n)return i;
	return -1;
}

int tvBarStep=2;   // columns per window number on the menu bar

// Where window number n is on the menu bar, or -1 when it is not shown. The
// numbers sit right-aligned before the clock, two columns apart when there is
// room, else one.
int TvBarNumX(int n)
{
	if(TvNumWin(n)<0)return -1;
	int count=0;
	int k=0;
	for(int i=1;i<=TV_MAXNUM;i++)
		if(TvNumWin(i)>=0)
		{
			if(i<n)k++;
			count++;
		}
	int left=0;
	int bars=TvBarCount();
	if(bars>0)left=TvMenuX(bars-1)+HotLen(&tvMenu[bars-1].title[0])+2;
	int right=tvW-11;
	tvBarStep=2;
	if(right-left<count*2)tvBarStep=1;
	int x=right-(count-1-k)*tvBarStep;
	if(x<left)return -1;
	return x;
}

void TvDrawMenuBar()
{
	TvClip(0,0,tvW,tvH);
	TvFill(0,0,tvW,1,' ',A_MENU);
	for(int i=0;i<tvNMenu;i++)
	if(!tvMenu[i].popup)
	{
		int x=TvMenuX(i);
		int at=A_MENU;
		int hot=A_MENU_HOT;
		if(menuOpen==i)
		{
			at=A_MENU_SEL;
			hot=A_MENU_SELHOT;
			TvFill(x-1,0,HotLen(&tvMenu[i].title[0])+2,1,' ',at);
		}
		TvHotText(x,0,&tvMenu[i].title[0],at,hot);
	}
	char clk[16];
	snprintf(&clk[0],16,"%02i:%02i:%02i",term_time(0),term_time(1),term_time(2));
	TvText(tvW-9,0,&clk[0],A_MENU);
	// the window numbers, to bring one to the front with a click
	int top=TvTop();
	for(int n=1;n<=TV_MAXNUM;n++)
	{
		int w=TvNumWin(n);
		int x=TvBarNumX(n);
		if((w>=0)&&(x>=0))
		{
			int at=A_MENU;
			if(w==top)at=A_MENU_SEL;
			if(tvBarStep==2)TvPut(x-1,0,' ',at);
			TvPut(x,0,TvNumChar(n),at);
			if(tvBarStep==2)TvPut(x+1,0,' ',at);
		}
	}
}

// Draws menu n with item sel highlighted.
void TvDrawMenuList(int n, int sel)
{
	int x;
	int y;
	int w;
	int h;
	TvMenuBox(n,x,y,w,h);
	TvClip(0,0,tvW,tvH);
	TvShadow(x,y,w,h);
	TvFill(x,y,w,h,' ',A_MENU);
	TvFrame(x,y,w,h,0,A_MENU);
	TMenu& m=tvMenu[n];
	for(int i=0;i<m.count;i++)
	{
		TItem& it=tvItem[m.first+i];
		int ry=y+1+i;
		if(it.text[0]==0)
		{
			for(int k=1;k<w-1;k++)
				TvPut(x+k,ry,G_HORZ,A_MENU);
			TvPut(x,ry,0x251C,A_MENU);
			TvPut(x+w-1,ry,0x2524,A_MENU);
		}
		else
		{
			int at=A_MENU;
			int hot=A_MENU_HOT;
			if(i==sel)
			{
				at=A_MENU_SEL;
				hot=A_MENU_SELHOT;
				TvFill(x+1,ry,w-2,1,' ',at);
			}
			TvHotText(x+2,ry,&it.text[0],at,hot);
			char hint[32];
			TvItemHint(m.first+i,&hint[0],32);
			TvText(x+w-2-StrLen(&hint[0]),ry,&hint[0],at);
			if(it.sub>=0)TvPut(x+w-2,ry,0x25BA,at);
		}
	}
}

void TvDrawDropDown()
{
	if(menuOpen<0)return;
	TvDrawMenuList(menuOpen,menuSel);
	if(menuSub>=0)TvDrawMenuList(menuSub,subSel);
}

void TvDrawStatus()
{
	TvClip(0,0,tvW,tvH);
	TvFill(0,tvH-1,tvW,1,' ',A_STATUS);
	TvStatusUpdate();
	int gap=TvStatusGap();
	int x=1;
	for(int i=0;i<tvNStatus;i++)
	{
		if(!TvStatusShown(i))continue;
		int at=A_STATUS;
		int hot=A_STATUS_HOT;
		if((dragMode==8)&&(dragCtl==i)&&pressedInside)
		{
			at=A_STATUS_SEL;
			hot=A_STATUS_SELHOT;
		}
		char t[64];
		TvStatusText(i,&t[0],64);
		x=TvHotText(x,tvH-1,&t[0],at,hot);
		x=x+gap;
	}
}

void TvSnapOutline();

// The vertical gradient desktop. Each cell is an upper half block, so a row has two
// colours, top and bottom. With 24-bit colour (and in graphic windows) each row is
// one role of its own (R_GRAD+row) holding its two colours exactly. With only xterm's
// 256 the colours are spread over the half cells by Floyd-Steinberg error diffusion,
// in serpentine order, worked out again only when the size or the colours change.
#define TV_DITHER_NONE 0      // tvDither: the nearest colour, in bands
#define TV_DITHER_DIFFUSE 1   // Floyd-Steinberg error diffusion
#define TV_DITHER_ORDERED 2   // an 8x8 Bayer matrix
int tvDither=TV_DITHER_DIFFUSE;
int tvGradKey=0;
int tvGradDit[19200];      // TV_MAXW*TV_MAXH: (upper<<8)|lower palette numbers
int tvGradErr[1452];       // two rows of (TV_MAXW+2)*3 errors

// The colour p of n down the gradient, 0xRRGGBB.
int TvGradAt(int p, int n)
{
	int a=tvDeskTop;
	int b=tvDeskBottom;
	if(n<2)return a;
	int c=0;
	for(int sh=16;sh>=0;sh=sh-8)
	{
		int x=(a>>sh)&255;
		int y=(b>>sh)&255;
		int v=(x*(n-1-p)+y*p+(n-1)/2)/(n-1);
		c=c|(v<<sh);
	}
	return c;
}

// The 8x8 Bayer matrix at x,y: 0..63, the bits of x^y and y interleaved, reversed.
int TvBayer(int x, int y)
{
	int a=x^y;
	int v=0;
	for(int b=0;b<3;b++)
		v=(v<<2)|(((a>>b)&1)<<1)|((y>>b)&1);
	return v;
}

// tvGradDit without error diffusion: the nearest colour, or with the Bayer matrix's
// offset added, about as wide as the palette's steps.
void TvGradPlain(int w, int rows)
{
	int n=rows*2;
	int spread=0;
	if(tvDither==TV_DITHER_ORDERED)
	{
		spread=56;
		if(tvColors16)spread=96;
	}
	for(int p=0;p<n;p++)
	{
		int c=TvGradAt(p,n);
		for(int x=0;x<w;x++)
		{
			int off=((TvBayer(x&7,p&7)*2+1)*spread)/128-spread/2;
			int v=0;
			for(int sh=16;sh>=0;sh=sh-8)
			{
				int u=((c>>sh)&255)+off;
				if(u<0)u=0;
				if(u>255)u=255;
				v=v|(u<<sh);
			}
			int idx=TvToPal(v);
			int i=(p/2)*TV_MAXW+x;
			if(p&1)tvGradDit[i]=tvGradDit[i]|idx;
			else tvGradDit[i]=idx<<8;
		}
	}
}

void TvGradDither(int w, int rows)
{
	if(tvDither!=TV_DITHER_DIFFUSE)
	{
		TvGradPlain(w,rows);
		return;
	}
	int n=rows*2;
	int stride=(TV_MAXW+2)*3;
	for(int i=0;i<stride*2;i++)
		tvGradErr[i]=0;
	for(int p=0;p<n;p++)
	{
		int c=TvGradAt(p,n);
		int cur=(p&1)*stride;
		int nxt=stride-cur;
		for(int i=0;i<stride;i++)
			tvGradErr[nxt+i]=0;
		int dir=1;
		int x=0;
		if(p&1)
		{
			dir=-1;
			x=w-1;
		}
		for(int k=0;k<w;k++)
		{
			int want[3];
			int got=0;
			int e=cur+(x+1)*3;
			int v=0;
			for(int ch=0;ch<3;ch++)
			{
				// errors are kept times 16
				int u=((c>>(16-ch*8))&255)+tvGradErr[e+ch]/16;
				if(u<0)u=0;
				if(u>255)u=255;
				want[ch]=u;
			}
			int idx=TvToPal((want[0]<<16)|(want[1]<<8)|want[2]);
			got=tvRgb256[idx];
			for(int ch=0;ch<3;ch++)
			{
				int err=want[ch]-((got>>(16-ch*8))&255);
				tvGradErr[e+dir*3+ch]=tvGradErr[e+dir*3+ch]+err*7;
				tvGradErr[nxt+(x+1-dir)*3+ch]=tvGradErr[nxt+(x+1-dir)*3+ch]+err*3;
				tvGradErr[nxt+(x+1)*3+ch]=tvGradErr[nxt+(x+1)*3+ch]+err*5;
				tvGradErr[nxt+(x+1+dir)*3+ch]=tvGradErr[nxt+(x+1+dir)*3+ch]+err;
			}
			int i=(p/2)*TV_MAXW+x;
			if(p&1)tvGradDit[i]=tvGradDit[i]|idx;
			else tvGradDit[i]=idx<<8;
			x=x+dir;
		}
	}
}

void TvDrawGradient()
{
	int rows=tvH-2;
	if(rows<1)return;
	int key=((((tvDeskTop*31+tvDeskBottom)*31+tvW)*131+rows*2+tvTrueColor)*3+tvColors16)*5+tvDither;
	if(key!=tvGradKey)
	{
		tvGradKey=key;
		if(!tvTrueColor)TvGradDither(tvW,rows);
		else
			for(int j=0;j<rows;j++)
			{
				int r=R_GRAD+j;
				int sh=r+TV_MAXH;
				tvRFg[r]=0xFF000000|TvGradAt(j*2,rows*2);
				tvRBg[r]=0xFF000000|TvGradAt(j*2+1,rows*2);
				tvRFg[sh]=TvShade(tvRFg[r]);
				tvRBg[sh]=TvShade(tvRBg[r]);
				tvRFg256[r]=TvTo256(tvRFg[r]);
				tvRBg256[r]=TvTo256(tvRBg[r]);
				tvRFg256[sh]=TvTo256(tvRFg[sh]);
				tvRBg256[sh]=TvTo256(tvRBg[sh]);
			}
		// the cells may keep their attributes, so all of them are sent again
		for(int i=0;i<TV_CELLS;i++)
			tvPrevCh[i]=-1;
	}
	for(int j=0;j<rows;j++)
	{
		if(tvTrueColor)
		{
			TvFill(0,j+1,tvW,1,G_UPHALF,TV_ROLE|(R_GRAD+j));
			continue;
		}
		for(int x=0;x<tvW;x++)
		{
			int v=tvGradDit[j*TV_MAXW+x];
			if((v>>8)==(v&255))TvPut(x,j+1,' ',TV_C256|v);
			else TvPut(x,j+1,G_UPHALF,TV_C256|v);
		}
	}
}

void TvDrawDesk()
{
	if(tvDeskCh==TV_DESK_GRADIENT)
	{
		TvDrawGradient();
		return;
	}
	if(tvDeskCh>=0)
	{
		TvFill(0,1,tvW,tvH-2,tvDeskCh,A_DESK);
		return;
	}
	for(int y=1;y<tvH-1;y++)
		for(int x=0;x<tvW;x++)
		{
			int ch=G_LIGHT;
			if(tvDeskCh==TV_DESK_VSTRIPES)
			{
				if(x&1)ch=G_MEDIUM;
			}
			else
			{
				int k=(x+y)%3;
				if(k==0)ch=' ';
				if(k==2)ch=G_MEDIUM;
			}
			TvPut(x,y,ch,A_DESK);
		}
}

void TvRedraw()
{
	// a new redraw for TvShadowCell; the marks start cleared, as globals may not be
	if(tvShadeGen==0)
		for(int i=0;i<TV_CELLS;i++)
			tvShadeG[i]=0;
	tvShadeGen++;
	tvCurX=-1;
	tvCurBig=0;
	tvCurHide=0;
	tvBlinkUsed=0;
	tvPixN=0;
	TvClip(0,0,tvW,tvH);
	TvDrawDesk();
	for(int i=0;i<tvNZ;i++)
		TvDrawWin(tvZ[i]);
	TvSnapOutline();
	TvDrawMenuBar();
	TvDrawStatus();
	TvDrawCombo();
	TvDrawDropDown();
	if(menuOpen>=0)tvCurX=-1;
	TvFlush();
	tvDirty=0;
}

// ---------------------------------------------------------------- input decoding

int ReadParam(int& c)
{
	int n=0;
	while((c>='0')&&(c<='9'))
	{
		n=n*10+c-'0';
		c=term_read(50);
	}
	return n;
}

void DecodeMouse()
{
	int c=term_read(50);
	int b=ReadParam(c);
	c=term_read(50);
	int x=ReadParam(c);
	c=term_read(50);
	int y=ReadParam(c);
	evX=x-1;
	evY=y-1;
	evBtn=b&3;
	// the keys held: 4 Shift, 8 Alt, 16 Ctrl (a terminal may keep some for itself)
	evMod=0;
	if(b&4)evMod=evMod|MOD_SHIFT;
	if(b&8)evMod=evMod|MOD_ALT;
	if(b&16)evMod=evMod|MOD_CTRL;
	if(b&64)
	{
		evType=EV_WHEEL;
		evWheel=1;
		if(b&1)evWheel=-1;
		return;
	}
	if(c=='m')
		evType=EV_MUP;
	else if((b&32)&&((b&3)==3))
		evType=EV_MMOVE;
	else if(b&32)
		evType=EV_MDRAG;
	else
		evType=EV_MDOWN;
}

// Reads bracketed paste up to its closing ESC[201~, or until the input goes quiet.
void ReadPaste()
{
	char* close="\x1b[201~";
	int match=0;
	int cr=0;
	tvPasteN=0;
	tvPasteLost=0;
	while(true)
	{
		int c=term_read(500);
		if(c<0)break;
		int want=close[match];
		if(c==want)
		{
			match++;
			if(match==6)break;
		}
		else
		{
			// nothing but ESC starts the closing sequence, so a failed match is plain text
			for(int k=0;k<match;k++)
			{
				if(tvPasteN<TV_PASTEMAX)
				{
					tvPaste[tvPasteN]=close[k];
					tvPasteN++;
				}
				else tvPasteLost=1;
			}
			match=0;
			if(c==27)
				match=1;
			else
			{
				// a line end is CR, LF or CR LF, and a NUL cannot be held in a line
				int skip=(c==0);
				int isCr=(c==13);
				if(isCr)c=10;
				else if((c==10)&&cr)skip=1;
				cr=isCr;
				if(!skip)
				{
					if(tvPasteN<TV_PASTEMAX)
					{
						tvPaste[tvPasteN]=c;
						tvPasteN++;
					}
					else tvPasteLost=1;
				}
			}
		}
	}
	evType=EV_PASTE;
}

int tvEscHeld=0;   // an ESC already read starts the next key

void DecodeCSI()
{
	int c=term_read(50);
	if(c=='<')
	{
		DecodeMouse();
		return;
	}
	int p=ReadParam(c);
	int semi=(c==';');
	evMod=0;
	if(c==';')
	{
		c=term_read(50);
		int m=ReadParam(c);
		if(m>0)evMod=m-1;
		while(c==';')
		{
			c=term_read(50);
			ReadParam(c);
		}
	}
	if((c=='~')&&(p==200))
	{
		ReadPaste();
		return;
	}
	evType=EV_KEY;
	evKey=0;
	if(c=='A')evKey=K_UP;
	if(c=='B')evKey=K_DOWN;
	if(c=='C')evKey=K_RIGHT;
	if(c=='D')evKey=K_LEFT;
	if(c=='H')evKey=K_HOME;
	if(c=='F')evKey=K_END;
	// ESC [2D: the modifier as the only number, as some terminals send it
	if((evKey!=0)&&!semi&&(p>=2)&&(p<=16))evMod=p-1;
	// rxvt: ESC [a..d are Shift with the arrows
	if((c>='a')&&(c<='d'))
	{
		if(c=='a')evKey=K_UP;
		if(c=='b')evKey=K_DOWN;
		if(c=='c')evKey=K_RIGHT;
		if(c=='d')evKey=K_LEFT;
		evMod=MOD_SHIFT;
	}
	// rxvt: ESC [5$ is Shift+PgUp, ESC [5^ Ctrl+PgUp, ESC [5@ both
	if((c=='$')||(c=='^')||(c=='@'))
	{
		if(c=='$')evMod=MOD_SHIFT;
		if(c=='^')evMod=MOD_CTRL;
		if(c=='@')evMod=MOD_SHIFT|MOD_CTRL;
		c='~';
	}
	if(c=='Z')evKey=K_BTAB;
	// F1..F4 with a modifier: ESC [1;2S is Shift+F4
	if((c>='P')&&(c<='S'))evKey=K_F1+c-'P';
	if(c=='~')
	{
		if((p==1)||(p==7))evKey=K_HOME;
		if((p==4)||(p==8))evKey=K_END;
		if(p==2)evKey=K_INS;
		if(p==3)evKey=K_DEL;
		if(p==5)evKey=K_PGUP;
		if(p==6)evKey=K_PGDN;
		if(p==29)evKey=K_MENU;
		if((p>=11)&&(p<=15))evKey=K_F1+p-11;
		if((p>=17)&&(p<=21))evKey=K_F6+p-17;
		if((p>=23)&&(p<=24))evKey=K_F11+p-23;
	}
	if(evKey==0)evType=EV_NONE;
}

// TV_GL (with TV_GFX) picks the OpenGL backend instead of the Graph one. The
// choice is made with a marker, since #ifdef blocks must not nest here.
#ifdef TV_GFX
#ifndef TV_TERM_HINT
#define TV_TERM_HINT "the terminal build of this program"
#endif
// Leaves at once, with a word on what to run instead, when there is no display to
// open the window on: over ssh, or on a text console. A shared memory or OpenGL
// window does not work across the network even with X11 forwarding.
void TvNoDisplay(char* why)
{
	printf("%s\n",why);
	printf("This build draws in a window, so it needs a local graphic desktop; over ssh\n");
	printf("or on a text console run " TV_TERM_HINT " instead.\n");
	exit(1);
}

void TvNeedDisplay()
{
	if(!run_has_display())TvNoDisplay("No graphic display: neither DISPLAY nor WAYLAND_DISPLAY is set.");
}
#endif

#ifdef TV_GFX
#define TV_GFX_GRAPH
#endif
#ifdef TV_GL
#undef TV_GFX_GRAPH
#include "../tui/tvgl.h"
#endif
#ifdef TV_GFX_GRAPH
#include "../tui/tvgfx.h"
#endif

void TvReadEvent(int timeoutMs)
{
#ifdef TV_GFX
	GfxReadEvent(timeoutMs);
	return;
#endif
	evType=EV_NONE;
	evMod=0;
	evUtfN=0;
	int c=-1;
	if(tvEscHeld)
	{
		c=27;
		tvEscHeld=0;
	}
	else c=term_read(timeoutMs);
	if(c<0)return;
	if(c==27)
	{
		int n=term_read(25);
		if(n<0)
		{
			evType=EV_KEY;
			evKey=K_ESC;
		}
		else if(n==27)
		{
			// Esc, and at once the next key's sequence: not Alt+Esc
			evType=EV_KEY;
			evKey=K_ESC;
			tvEscHeld=1;
		}
		else if(n=='[')
			DecodeCSI();
		else if(n=='O')
		{
			int k=term_read(50);
			evType=EV_KEY;
			evKey=0;
			// ESC O2D: a modifier before the key
			if((k>='2')&&(k<='9'))
			{
				evMod=k-'1';
				k=term_read(50);
			}
			// rxvt: ESC Oa..d are Ctrl with the arrows
			if((k>='a')&&(k<='d'))
			{
				evMod=MOD_CTRL;
				k=k-32;
			}
			// the keypad in application mode: its characters, and + - * with a
			// modifier as keys of their own
			int kp=0;
			if((k>='p')&&(k<='y'))kp='0'+k-'p';
			if(k=='k')kp='+';
			if(k=='m')kp='-';
			if(k=='j')kp='*';
			if(k=='o')kp='/';
			if(k=='n')kp='.';
			if(k=='l')kp=',';
			if(k=='X')kp='=';
			if(k=='M')kp=K_ENTER;
			if(kp!=0)
			{
				evKey=kp;
				if(evMod!=0)
				{
					if(kp=='+')evKey=K_KPADD;
					else if(kp=='-')evKey=K_KPSUB;
					else if(kp=='*')evKey=K_KPMUL;
					else evMod=0;
				}
				return;
			}
			if((k>='P')&&(k<='S'))evKey=K_F1+k-'P';
			if(k=='A')evKey=K_UP;
			if(k=='B')evKey=K_DOWN;
			if(k=='C')evKey=K_RIGHT;
			if(k=='D')evKey=K_LEFT;
			if(k=='H')evKey=K_HOME;
			if(k=='F')evKey=K_END;
			if(evKey==0)evType=EV_NONE;
		}
		else
		{
			evType=EV_KEY;
			evKey=K_ALT+LowerKey(n);
		}
		return;
	}
	if(c>=0xC0)
	{
		// a multi-byte UTF-8 character: evUtf holds it, evKey is a stand-in
		int more=1;
		if(c>=0xE0)more=2;
		if(c>=0xF0)more=3;
		evUtf[0]=c;
		evUtfN=1;
		for(int i=0;i<more;i++)
		{
			int n=term_read(10);
			if(n>=0)
			{
				evUtf[evUtfN]=n;
				evUtfN++;
			}
		}
		evUtf[evUtfN]=0;
		if(evUtfN!=more+1)evUtfN=0;
		c='?';
	}
	if(c==8)c=K_BACKSPACE;
	if(c==10)c=K_ENTER;
	evType=EV_KEY;
	evKey=c;
}

// ---------------------------------------------------------------- behaviour

// A dialog made bigger (tvDlgResize): a list, field or progress bar with nothing
// to its right grows wider (a slider keeps its width, for the value programs write
// beside it), and a list or view with no other below it taller; what is to the
// right of a widening control or below a growing one moves with it, and buttons
// below everything else go down and stay centred. Worked out once, from the
// dialog's own layout, when it is first resized.
int TvRowsMeet(TCtl& a, TCtl& b)
{
	return (a.y<b.y+b.h)&&(b.y<a.y+a.h);
}

int TvColsMeet(TCtl& a, TCtl& b)
{
	return (a.x<b.x+b.w)&&(b.x<a.x+a.w);
}

int TvTallCtl(TCtl& c)
{
	if((c.type==C_LIST)||(c.type==C_VIEW))
		if(c.h>=3)return 1;
	return 0;
}

void TvDlgAnchors(int win)
{
	int low=0;   // the bottom of the lowest control that is not a button
	for(int i=0;i<TV_MAXCTL;i++)
	{
		TCtl& c=tvCtl[i];
		if(c.used&&(c.win==win))
		{
			c.anchor=0;
			if((c.type!=C_BUTTON)&&(c.y+c.h>low))low=c.y+c.h;
		}
	}
	for(int i=0;i<TV_MAXCTL;i++)
	{
		TCtl& c=tvCtl[i];
		if(c.used&&(c.win==win))
		{
			int wide=(c.type==C_LIST)||(c.type==C_VIEW)||(c.type==C_INPUT)||(c.type==C_COMBO)||(c.type==C_PROGRESS);
			int tall=TvTallCtl(c);
			for(int j=0;j<TV_MAXCTL;j++)
			{
				TCtl& d=tvCtl[j];
				if(d.used&&(d.win==win)&&(j!=i))
				{
					if((d.x>=c.x+c.w)&&TvRowsMeet(c,d))wide=0;
					if((d.y>=c.y+c.h)&&TvColsMeet(c,d)&&TvTallCtl(d))tall=0;
				}
			}
			if(wide)c.anchor=c.anchor|1;
			if(tall)c.anchor=c.anchor|2;
		}
	}
	for(int i=0;i<TV_MAXCTL;i++)
	{
		TCtl& c=tvCtl[i];
		if(c.used&&(c.win==win))
		{
			int right=0;
			int down=0;
			for(int j=0;j<TV_MAXCTL;j++)
			{
				TCtl& d=tvCtl[j];
				if(d.used&&(d.win==win)&&(j!=i))
				{
					if((d.anchor&1)&&(d.x+d.w<=c.x)&&TvRowsMeet(c,d))right=1;
					if((d.anchor&2)&&(d.y+d.h<=c.y)&&TvColsMeet(c,d))down=1;
				}
			}
			if((c.type==C_BUTTON)&&(c.y>=low))down=1;
			if(!(c.anchor&1))
			{
				if(right)c.anchor=c.anchor|8;
				else if((c.type==C_BUTTON)&&(c.y>=low))c.anchor=c.anchor|16;
			}
			if(!(c.anchor&2))
				if(down)c.anchor=c.anchor|4;
		}
	}
}

// Moves and sizes the controls of dialog win, which was ow*oh, for its size now.
void TvDlgLayout(int win, int ow, int oh)
{
	TWin& t=tvWin[win];
	int dw=t.w-ow;
	int dh=t.h-oh;
	int half=(t.w-t.mw)/2-(ow-t.mw)/2;
	for(int i=0;i<TV_MAXCTL;i++)
	{
		TCtl& c=tvCtl[i];
		if(c.used&&(c.win==win))
		{
			if(c.anchor&1)c.w=c.w+dw;
			if(c.anchor&2)c.h=c.h+dh;
			if(c.anchor&4)c.y=c.y+dh;
			if(c.anchor&8)c.x=c.x+dw;
			if(c.anchor&16)c.x=c.x+half;
		}
	}
}

// A window dropped with the pointer on the left or right edge of the screen
// (tvSnap) takes that half of the desktop, side 1 or 2, and keeps the size it had
// for when it is dragged away; on the top edge, side 3, it is zoomed to the whole
// desktop. The bottom edge does nothing.
void TvSnapRect(int side, int& x, int& y, int& w, int& h)
{
	int dh=tvH-2;
	x=0;
	y=1;
	w=tvW;
	h=dh;
	if(side==1)w=tvW/2;
	if(side==2)
	{
		x=tvW/2;
		w=tvW-x;
	}
}

void TvSnapPlace(int id)
{
	TWin& t=tvWin[id];
	TvSnapRect(t.snapped,t.x,t.y,t.w,t.h);
	tvDirty=1;
}

// While a window is dragged with the pointer on a screen edge, a dashed frame
// shows the half it would take.
int tvSnapShow=0;

void TvSnapOutline()
{
	if((dragMode!=1)||(tvSnapShow==0))return;
	int x=0;
	int y=0;
	int w=0;
	int h=0;
	TvSnapRect(tvSnapShow,x,y,w,h);
	int at=A_WIN_ICON;
	TvClip(0,1,tvW,tvH-1);
	for(int i=1;i<w-1;i++)
	{
		TvPut(x+i,y,G_DASHH,at);
		TvPut(x+i,y+h-1,G_DASHH,at);
	}
	for(int j=1;j<h-1;j++)
	{
		TvPut(x,y+j,G_DASHV,at);
		TvPut(x+w-1,y+j,G_DASHV,at);
	}
	TvPut(x,y,G_TL,at);
	TvPut(x+w-1,y,G_TR,at);
	TvPut(x,y+h-1,G_BL,at);
	TvPut(x+w-1,y+h-1,G_BR,at);
}

void TvZoom(int id);

void TvSnap(int id, int side)
{
	TWin& t=tvWin[id];
	if(side==3)
	{
		if(!t.zoomed)TvZoom(id);
		return;
	}
	if(!t.snapped)
	{
		t.sw=t.w;
		t.sh=t.h;
	}
	t.snapped=side;
	t.zoomed=0;
	TvSnapPlace(id);
}

// The edge the pointer is on for a drop, or 0.
int TvSnapSide(int x, int y)
{
	if(x<=0)return 1;
	if(x>=tvW-1)return 2;
	if(y<=0)return 3;
	return 0;
}

void TvZoom(int id)
{
	if(id<0)return;
	TWin& t=tvWin[id];
	if(!(t.flags&WF_RESIZE))return;
	if(t.zoomed)
	{
		t.x=t.zx;
		t.y=t.zy;
		t.w=t.zw;
		t.h=t.zh;
		t.zoomed=0;
	}
	else
	{
		t.zx=t.x;
		t.zy=t.y;
		t.zw=t.w;
		t.zh=t.h;
		t.x=0;
		t.y=1;
		t.w=tvW;
		t.h=tvH-2;
		t.zoomed=1;
		t.snapped=0;
	}
	tvDirty=1;
}

void TvCascade()
{
	int n=0;
	for(int i=0;i<tvNZ;i++)
	{
		TWin& t=tvWin[tvZ[i]];
		t.zoomed=0;
		t.snapped=0;
		t.x=n*2;
		t.y=1+n;
		if(t.flags&WF_RESIZE)
		{
			t.w=tvW-t.x;
			t.h=tvH-1-t.y;
		}
		n++;
	}
	tvDirty=1;
}

void TvTile()
{
	int cnt=0;
	for(int i=0;i<tvNZ;i++)
		if(tvWin[tvZ[i]].flags&WF_RESIZE)cnt++;
	if(cnt==0)return;
	int cols=1;
	while(cols*cols<cnt)cols++;
	int rows=(cnt+cols-1)/cols;
	int cw=tvW/cols;
	int ch=(tvH-2)/rows;
	int n=0;
	for(int i=0;i<tvNZ;i++)
	{
		TWin& t=tvWin[tvZ[i]];
		if(t.flags&WF_RESIZE)
		{
			t.zoomed=0;
			t.snapped=0;
			t.x=(n%cols)*cw;
			t.y=1+(n/cols)*ch;
			t.w=cw;
			t.h=ch;
			if(n%cols==cols-1)t.w=tvW-t.x;
			if(n/cols==rows-1)t.h=tvH-1-t.y;
			n++;
		}
	}
	tvDirty=1;
}

void TvOpenMenu(int n);

void TvWinList();
void TvKeysDialog();

void TvCommand(int cmd)
{
	tvDirty=1;
	int top=TvTop();
	if(cmd==CM_NEXT)
	{
		// the back window comes to the front
		if(tvNZ>1)TvToFront(tvZ[0]);
	}
	else if(cmd==CM_PREV)
	{
		if(tvNZ>1)
		{
			for(int i=tvNZ-1;i>0;i--)
				tvZ[i]=tvZ[i-1];
			tvZ[0]=top;
		}
	}
	else if(cmd==CM_ZOOM)TvZoom(top);
	else if(cmd==CM_CLOSE)
	{
		if(top>=0)
			if(TvAppCanClose(top))TvClose(top);
	}
	else if(cmd==CM_CASCADE)TvCascade();
	else if(cmd==CM_TILE)TvTile();
	else if(cmd==CM_MENU)TvOpenMenu(0);
	else if(cmd==CM_KEYS)
	{
		if(top>=0)
			if(tvWin[top].modal)return;
		TvKeysDialog();
	}
	else if(cmd==CM_WINLIST)
	{
		if(top>=0)
			if(tvWin[top].modal)return;
		TvWinList();
	}
	else if((cmd>=CM_WINGO)&&(cmd<CM_WINGO+TV_MAXWIN))
	{
		if(top>=0)
			if(tvWin[top].modal)return;
		if(tvWin[cmd-CM_WINGO].used)TvToFront(cmd-CM_WINGO);
	}
	else TvAppCommand(cmd);
}

void TvFire(int win, int id)
{
	TCtl& c=tvCtl[id];
	if(tvWin[win].modal)
		tvWin[win].result=c.cmd;
	else
		TvAppButton(win,id,c.cmd);
	tvDirty=1;
}

void TvSelect(int win, int id)
{
	TCtl& c=tvCtl[id];
	if(c.type==C_CHECK)
	{
		c.val=!c.val;
		if(c.cmd!=0)TvChanged(win,id);
	}
	else if(c.type==C_RADIO)
	{
		for(int i=0;i<TV_MAXCTL;i++)
			if(tvCtl[i].used)
				if((tvCtl[i].win==win)&&(tvCtl[i].type==C_RADIO)&&(tvCtl[i].group==c.group))
					tvCtl[i].val=0;
		c.val=1;
		if(c.cmd!=0)TvChanged(win,id);
	}
	else if(c.type==C_BUTTON)
		TvFire(win,id);
	else if(c.type==C_COMBO)
		TvComboOpen(id);
	tvDirty=1;
}

void TvFocusStep(int win, int dir)
{
	TWin& t=tvWin[win];
	int i=t.focus;
	if(i<0)i=0;
	for(int k=0;k<TV_MAXCTL;k++)
	{
		i=(i+dir+TV_MAXCTL)%TV_MAXCTL;
		if(tvCtl[i].used)
			if((tvCtl[i].win==win)&&TvFocusable(tvCtl[i].type))
			{
				t.focus=i;
				tvDirty=1;
				return;
			}
	}
}

void TvInputInsert(TCtl& c, char* s, int n)
{
	int len=StrLen(&c.text[0]);
	if(len+n>198)return;
	for(int i=len;i>=c.val;i--)
		c.text[i+n]=c.text[i];
	for(int i=0;i<n;i++)
		c.text[c.val+i]=s[i];
	c.val=c.val+n;
}

// Keys for the focused control. Returns 1 if the key was used.
int TvCtlKey(int win, int key)
{
	TWin& t=tvWin[win];
	if(t.focus<0)return 0;
	TCtl& c=tvCtl[t.focus];
	if(c.type==C_INPUT)
	{
		if(TvHistKey(t.focus,key))return 1;
		int len=StrLen(&c.text[0]);
		if(key==K_LEFT){c.val=TvPrevChar(&c.text[0],c.val);return 1;}
		if(key==K_RIGHT){if(c.val<len)TvUtf8(&c.text[0],c.val);return 1;}
		if(key==K_HOME){c.val=0;return 1;}
		if(key==K_END){c.val=len;return 1;}
		if(key==K_BACKSPACE)
		{
			if(c.val>0)
			{
				int p=TvPrevChar(&c.text[0],c.val);
				int gone=c.val-p;
				for(int i=p;i<=len-gone;i++)
					c.text[i]=c.text[i+gone];
				c.val=p;
			}
			return 1;
		}
		if(key==K_DEL)
		{
			if(c.val<len)
			{
				int q=c.val;
				TvUtf8(&c.text[0],q);
				int gone=q-c.val;
				for(int i=c.val;i<=len-gone;i++)
					c.text[i]=c.text[i+gone];
			}
			return 1;
		}
		if(key==22)
		{
			// Ctrl+V: the desktop clipboard's first line
			char clip[200];
			int n=clip_get(&clip[0],198);
			if(n==-2)n=198;
			int k=0;
			while((k<n)&&(clip[k]!=10)&&(clip[k]!=13))k++;
			// not cutting a UTF-8 character in two
			if(k==198)
				while((k>0)&&((clip[k]&192)==128))k--;
			if(k>0)TvInputInsert(c,&clip[0],k);
			return 1;
		}
		if(evUtfN>0)
		{
			TvInputInsert(c,&evUtf[0],evUtfN);
			return 1;
		}
		if((key>=32)&&(key<127))
		{
			char one[2];
			one[0]=key;
			one[1]=0;
			TvInputInsert(c,&one[0],1);
			return 1;
		}
		return 0;
	}
	if(c.type==C_LIST)
	{
		int n=TvListCount(c);
		int v=c.val;
		if(key==K_UP)v--;
		else if(key==K_DOWN)v++;
		else if(key==K_PGUP)v=v-c.h;
		else if(key==K_PGDN)v=v+c.h;
		else if(key==K_HOME)v=0;
		else if(key==K_END)v=n-1;
		else return 0;
		if(v>=n)v=n-1;
		if(v<0)v=0;
		c.val=v;
		return 1;
	}
	if(c.type==C_SLIDER)
	{
		int v=c.val;
		int step=c.count/10;
		if(step<1)step=1;
		if(key==K_LEFT)v--;
		else if(key==K_RIGHT)v++;
		else if(key==K_PGDN)v=v-step;
		else if(key==K_PGUP)v=v+step;
		else if(key==K_HOME)v=0;
		else if(key==K_END)v=c.count;
		else return 0;
		TvSliderSet(win,t.focus,v);
		return 1;
	}
	if(c.type==C_COMBO)
	{
		if((key==K_F4)||((key==K_DOWN)&&(evMod&MOD_ALT)))
		{
			TvComboOpen(t.focus);
			return 1;
		}
		int n=TvListCount(c);
		int v=c.val;
		if(key==K_UP)v--;
		else if(key==K_DOWN)v++;
		else if(key==K_HOME)v=0;
		else if(key==K_END)v=n-1;
		else if(key!=' ')return 0;
		if(v>=n)v=n-1;
		if(v<0)v=0;
		if(v!=c.val)
		{
			c.val=v;
			TvChanged(win,t.focus);
		}
		if(key!=' ')return 1;
	}
	if(key==' ')
	{
		TvSelect(win,t.focus);
		return 1;
	}
	return 0;
}

// Presses the window's default button. Returns 1 if it has one.
int TvFireDefault(int win)
{
	for(int i=0;i<TV_MAXCTL;i++)
		if(tvCtl[i].used)
			if((tvCtl[i].win==win)&&tvCtl[i].isDefault)
			{
				TvFire(win,i);
				return 1;
			}
	return 0;
}

int TvDialogKey(int win, int key)
{
	TWin& t=tvWin[win];
	if(TvCtlKey(win,key))
	{
		tvDirty=1;
		return 1;
	}
	if(key==K_TAB){TvFocusStep(win,1);return 1;}
	if(key==K_BTAB){TvFocusStep(win,-1);return 1;}
	if((key==K_DOWN)||(key==K_RIGHT)){if(t.focus>=0){TvFocusStep(win,1);return 1;}}
	if((key==K_UP)||(key==K_LEFT)){if(t.focus>=0){TvFocusStep(win,-1);return 1;}}
	if(key==K_ENTER)
	{
		if(t.focus>=0)
			if(tvCtl[t.focus].type==C_BUTTON)
			{
				TvFire(win,t.focus);
				return 1;
			}
		return TvFireDefault(win);
	}
	// hot letters: Alt+letter anywhere, the bare letter unless typing in a field
	int letter=0;
	if(key>K_ALT)
		letter=key-K_ALT;
	else if(key<127)
	{
		letter=LowerKey(key);
		if(t.focus>=0)
			if(tvCtl[t.focus].type==C_INPUT)letter=0;
	}
	if(letter!=0)
	{
		for(int i=0;i<TV_MAXCTL;i++)
			if(tvCtl[i].used)
				if(tvCtl[i].win==win)
					if(HotChar(&tvCtl[i].text[0])==letter)
					{
						if(tvCtl[i].type==C_LABEL)
						{
							// a label moves the focus to the control after it
							t.focus=i;
							TvFocusStep(win,1);
						}
						else
						{
							t.focus=i;
							TvSelect(win,i);
						}
						return 1;
					}
	}
	return 0;
}

int TvCtlAt(int win, int mx, int my)
{
	TWin& t=tvWin[win];
	for(int i=0;i<TV_MAXCTL;i++)
	{
		if(tvCtl[i].used)
			if((tvCtl[i].win==win)&&TvFocusable(tvCtl[i].type))
			{
				TCtl& c=tvCtl[i];
				int x=t.x+c.x;
				int y=t.y+c.y;
				if((mx>=x)&&(mx<x+c.w)&&(my>=y)&&(my<y+c.h))
					return i;
			}
	}
	return -1;
}

// Sends every EV_MDRAG to this window until the button is released, wherever the
// pointer goes. For an application's own scroll bar thumb.
void TvCaptureMouse(int win)
{
	dragWin=win;
	dragMode=4;
}

void TvListDragThumb(int win, int id, int my)
{
	TWin& t=tvWin[win];
	TCtl& c=tvCtl[id];
	int mxTop=TvListCount(c)-c.h;
	if(mxTop<0)mxTop=0;
	c.top=TvVBarPos(t.y+c.y,c.h,mxTop,my);
	// drawing scrolls the selection into view, so keep it inside the visible rows
	if(c.val<c.top)c.val=c.top;
	if(c.val>=c.top+c.h)c.val=c.top+c.h-1;
}

int lastClickCtl=-1;
float lastClickTime=0.;

void TvCtlMouseDown(int win, int id, int mx, int my)
{
	TWin& t=tvWin[win];
	TCtl& c=tvCtl[id];
	t.focus=id;
	tvDirty=1;
	if(c.type==C_BUTTON)
	{
		dragMode=3;
		dragCtl=id;
		dragWin=win;
		pressedInside=1;
	}
	else if((c.type==C_CHECK)||(c.type==C_RADIO))
	{
		dragMode=3;
		dragCtl=id;
		dragWin=win;
		pressedInside=1;
	}
	else if(c.type==C_SLIDER)
	{
		TvSliderSet(win,id,TvSliderAt(win,id,mx));
		dragMode=6;
		dragCtl=id;
		dragWin=win;
	}
	else if(c.type==C_COMBO)
		TvComboOpen(id);
	else if(c.type==C_VIEW)
	{
		TvCaptureMouse(win);
		TvAppMouse(win,EV_MDOWN,mx-t.x,my-t.y);
	}
	else if((c.type==C_INPUT)&&(c.hist>0)&&(mx==t.x+c.x+c.w-1))
		TvComboOpen(id);
	else if(c.type==C_INPUT)
	{
		int cols=mx-(t.x+c.x);
		int p=c.top;
		while((cols>0)&&(c.text[p]!=0))
		{
			TvUtf8(&c.text[0],p);
			cols--;
		}
		c.val=p;
	}
	else if(c.type==C_LIST)
	{
		int n=TvListCount(c);
		int ry=my-(t.y+c.y);
		if(mx==t.x+c.x+c.w-1)
		{
			int mxTop=n-c.h;
			if(mxTop<0)mxTop=0;
			int h=TvVBarHit(t.y+c.y,c.h,c.top,mxTop,my);
			if(h==2)
			{
				dragWin=win;
				dragCtl=id;
				dragMode=5;
				return;
			}
			int v=c.val;
			if(h==0)v--;
			if(h==1)v=v-c.h;
			if(h==3)v=v+c.h;
			if(h==4)v++;
			if(v>=n)v=n-1;
			if(v<0)v=0;
			c.val=v;
		}
		else if(c.top+ry<n)
		{
			// a second click on the same row soon after is a double click
			int k=c.top+ry;
			float now=Time();
			if((k==c.val)&&(id==lastClickCtl)&&(now-lastClickTime<0.4))
			{
				lastClickCtl=-1;
				TvFireDefault(win);
				return;
			}
			c.val=k;
			lastClickCtl=id;
			lastClickTime=now;
		}
	}
}

int TvWinAt(int x, int y)
{
	for(int i=tvNZ-1;i>=0;i--)
	{
		TWin& t=tvWin[tvZ[i]];
		if((x>=t.x)&&(x<t.x+t.w)&&(y>=t.y)&&(y<t.y+t.h))
			return tvZ[i];
	}
	return -1;
}

// The number of menus on the menu bar, which come before the context menus.
int TvBarCount()
{
	int n=0;
	while(n<tvNMenu)
	{
		if(tvMenu[n].popup)break;
		n++;
	}
	return n;
}

void TvCloseMenu()
{
	menuOpen=-1;
	menuSub=-1;
	tvDirty=1;
}

void TvOpenMenu(int n)
{
	menuOpen=n;
	menuSub=-1;
	menuSel=0;
	if(n==tvWinMenu)
	{
		TvWinMenuFill();
		menuSel=tvWinMenuSel;
	}
	else if(tvItem[tvMenu[n].first].text[0]==0)menuSel=1;
	tvDirty=1;
}

// Opens a context menu with its top left corner at x,y, or at the text cursor
// (else the middle of the top window) when x<0.
void TvOpenPopup(int n, int x, int y)
{
	if((n<0)||(n>=tvNMenu))return;
	if(x<0)
	{
		x=tvW/2;
		y=tvH/2;
		if(tvCurX>=0)
		{
			x=tvCurX;
			y=tvCurY+1;
		}
		else
		{
			int top=TvTop();
			if(top>=0)
			{
				x=tvWin[top].x+tvWin[top].w/3;
				y=tvWin[top].y+2;
			}
		}
	}
	popX=x;
	popY=y;
	popArmed=0;
	TvOpenMenu(n);
}

// Opens the submenu of the selected item, beside it: on the right, or on the left
// when the right has no room.
void TvOpenSub()
{
	int s=tvItem[tvMenu[menuOpen].first+menuSel].sub;
	if(s<0)return;
	int x;
	int y;
	int w;
	int h;
	TvMenuBox(menuOpen,x,y,w,h);
	menuSub=s;
	subSel=0;
	if(tvItem[tvMenu[s].first].text[0]==0)subSel=1;
	subX=x+w-1;
	subY=y+menuSel;
	int sx;
	int sy;
	int sw;
	int sh;
	TvMenuBox(s,sx,sy,sw,sh);
	if(x+w-1+sw>tvW)subX=x-sw+1;
	tvDirty=1;
}

void TvMenuPick()
{
	int n=menuOpen;
	int sel=menuSel;
	if(menuSub>=0)
	{
		n=menuSub;
		sel=subSel;
	}
	TItem& it=tvItem[tvMenu[n].first+sel];
	if(it.sub>=0)
	{
		TvOpenSub();
		return;
	}
	int cmd=it.cmd;
	TvCloseMenu();
	if(cmd!=0)TvCommand(cmd);
}

// Moves the highlight in the submenu if one is open, else in the menu.
void TvMenuMove(int dir)
{
	int n=menuOpen;
	int sel=menuSel;
	if(menuSub>=0)
	{
		n=menuSub;
		sel=subSel;
	}
	TMenu& m=tvMenu[n];
	for(int k=0;k<m.count;k++)
	{
		sel=(sel+dir+m.count)%m.count;
		if(tvItem[m.first+sel].text[0]!=0)break;
	}
	if(menuSub>=0)subSel=sel;
	else menuSel=sel;
}

// The item of menu n whose hot letter is key, or -1.
int TvMenuHot(int n, int key)
{
	TMenu& m=tvMenu[n];
	for(int i=0;i<m.count;i++)
		if(HotChar(&tvItem[m.first+i].text[0])==LowerKey(key))return i;
	return -1;
}

void TvMenuKey(int key)
{
	tvDirty=1;
	if(menuSub>=0)
	{
		if((key==K_ESC)||(key==K_LEFT))
		{
			menuSub=-1;
			return;
		}
		if((key==K_UP)||(key==K_DOWN)||(key==K_ENTER)||(key<127))
		{
			if(key==K_UP)TvMenuMove(-1);
			else if(key==K_DOWN)TvMenuMove(1);
			else if(key==K_ENTER)TvMenuPick();
			else
			{
				int i=TvMenuHot(menuSub,key);
				if(i>=0)
				{
					subSel=i;
					TvMenuPick();
				}
			}
			return;
		}
		// Right, F10 and Alt+letter go on to the menu bar
		menuSub=-1;
		if(tvMenu[menuOpen].popup&&(key==K_RIGHT))return;
	}
	if((key==K_RIGHT)&&(tvItem[tvMenu[menuOpen].first+menuSel].sub>=0))TvOpenSub();
	else if(key==K_ESC)TvCloseMenu();
	else if((key==tvMenuKey)||(key==K_F10))TvCloseMenu();
	else if(tvMenu[menuOpen].popup&&((key==K_LEFT)||(key==K_RIGHT))){}
	else if(key==K_LEFT)TvOpenMenu((menuOpen+TvBarCount()-1)%TvBarCount());
	else if(key==K_RIGHT)TvOpenMenu((menuOpen+1)%TvBarCount());
	else if(key==K_UP)TvMenuMove(-1);
	else if(key==K_DOWN)TvMenuMove(1);
	else if(key==K_ENTER)TvMenuPick();
	else if(key>K_ALT)
	{
		for(int i=0;i<tvNMenu;i++)
			if(HotChar(&tvMenu[i].title[0])==key-K_ALT)TvOpenMenu(i);
	}
	else if(key<127)
	{
		int i=TvMenuHot(menuOpen,key);
		if(i>=0)
		{
			menuSel=i;
			TvMenuPick();
		}
	}
}

// Returns 1 if the menu is open or was opened by this click.
int TvMenuMouse(int ev)
{
	if(evY==0)
	{
		if((ev==EV_MDOWN)||(menuOpen>=0))
			for(int i=0;i<TvBarCount();i++)
			{
				int x=TvMenuX(i);
				if((evX>=x-1)&&(evX<x+HotLen(&tvMenu[i].title[0])+1))
				{
					if((ev==EV_MDOWN)&&(menuOpen==i))
						TvCloseMenu();
					else if(menuOpen!=i)
						TvOpenMenu(i);
					return 1;
				}
			}
		if((ev==EV_MDOWN)&&(menuOpen<0))
			for(int n=1;n<=TV_MAXNUM;n++)
			{
				int x=TvBarNumX(n);
				if(x>=0)
					if((evX==x)||((tvBarStep==2)&&(evX==x-1)))
					{
						TvToFront(TvNumWin(n));
						return 1;
					}
			}
		if(menuOpen<0)return 1;
	}
	if(menuOpen<0)return 0;
	int x;
	int y;
	int w;
	int h;
	if(menuSub>=0)
	{
		TvMenuBox(menuSub,x,y,w,h);
		if((evX>=x)&&(evX<x+w)&&(evY>=y)&&(evY<y+h))
		{
			int i=evY-y-1;
			if((evX>x)&&(evX<x+w-1)&&(i>=0)&&(i<h-2))
				if(tvItem[tvMenu[menuSub].first+i].text[0]!=0)
				{
					subSel=i;
					tvDirty=1;
					if(ev!=EV_MUP)popArmed=1;
					else if(popArmed||!tvMenu[menuOpen].popup)
						TvMenuPick();
				}
			return 1;
		}
	}
	TvMenuBox(menuOpen,x,y,w,h);
	if((evX>x)&&(evX<x+w-1)&&(evY>y)&&(evY<y+h-1))
	{
		int i=evY-y-1;
		TItem& it=tvItem[tvMenu[menuOpen].first+i];
		if((it.text[0]!=0)&&(it.sub>=0))
		{
			// pressing or dragging onto it opens its submenu; releasing there keeps it
			menuSel=i;
			if(ev!=EV_MUP)popArmed=1;
			if(menuSub!=it.sub)TvOpenSub();
			tvDirty=1;
		}
		else if(it.text[0]!=0)
		{
			menuSel=i;
			menuSub=-1;
			tvDirty=1;
			// the release of the click that opened a context menu picks nothing
			if(ev!=EV_MUP)popArmed=1;
			else if(popArmed||!tvMenu[menuOpen].popup)
				TvMenuPick();
		}
		return 1;
	}
	if(ev==EV_MDOWN)TvCloseMenu();
	return 1;
}

// The close (1) or zoom (2) box of window win under x,y, or 0.
int TvFramePart(int win, int x, int y)
{
	if(win<0)return 0;
	if(TvWinAt(x,y)!=win)return 0;
	TWin& t=tvWin[win];
	int rx=x-t.x;
	if(y!=t.y)return 0;
	if((rx>=2)&&(rx<=4))return 1;
	if(t.flags&WF_RESIZE)
		if((rx>=t.w-5)&&(rx<=t.w-3))return 2;
	return 0;
}

void TvKey();

// A click on status line item i: its command, or its key to the front window.
void TvStatusPress(int i)
{
	TStatus& s=tvStatus[i];
	if(s.cmd!=0)
	{
		TvCommand(s.cmd);
		return;
	}
	if(s.key==0)return;
	evKey=s.key;
	evMod=0;
	TvKey();
}

// The status line item at column x, or -1.
int TvStatusAt(int x)
{
	TvStatusUpdate();
	int gap=TvStatusGap();
	int sx=1;
	for(int i=0;i<tvNStatus;i++)
	{
		if(!TvStatusShown(i))continue;
		char t[64];
		TvStatusText(i,&t[0],64);
		int l=HotLen(&t[0]);
		if((x>=sx)&&(x<sx+l))return i;
		sx=sx+l+gap;
	}
	return -1;
}

void TvMouse()
{
	int ev=evType;
	// a move with no button only tells where the pointer is now (evX, evY)
	if(ev==EV_MMOVE)return;
	if(comboCtl>=0)
	{
		TvComboMouse(ev);
		return;
	}
	if(ev==EV_WHEEL)
	{
		int win=TvWinAt(evX,evY);
		if(win<0)return;
		int top=TvTop();
		if(tvWin[top].modal)
			if(win!=top)return;
		TWin& t=tvWin[win];
		int c=TvCtlAt(win,evX,evY);
		tvDirty=1;
		if(c>=0)
		{
			int ty=tvCtl[c].type;
			if((ty==C_LIST)||(ty==C_COMBO))
			{
				t.focus=c;
				if(evWheel>0)TvCtlKey(win,K_UP);
				else TvCtlKey(win,K_DOWN);
				return;
			}
			if(ty==C_SLIDER)
			{
				t.focus=c;
				TvSliderSet(win,c,tvCtl[c].val+evWheel);
				return;
			}
		}
		TvAppMouse(win,EV_WHEEL,evX-t.x,evY-t.y);
		return;
	}
	// a drag in progress owns the mouse
	if(dragMode!=0)
	{
		tvDirty=1;
		if(ev==EV_MUP)
		{
			int mode=dragMode;
			int win=dragWin;
			tvSnapShow=0;
			int ctl=dragCtl;
			dragMode=0;
			dragWin=-1;
			dragCtl=-1;
			if((mode==1)&&tvSnap&&(tvWin[win].flags&WF_RESIZE))
			{
				int side=TvSnapSide(evX,evY);
				if(side>0)TvSnap(win,side);
			}
			if(!pressedInside)return;
			if(mode==3)
				if(tvCtl[ctl].used)TvSelect(win,ctl);
			if(mode==7)
				if(tvWin[win].used)
				{
					if(ctl==2)TvZoom(win);
					else if(tvWin[win].modal)tvWin[win].result=CM_CANCEL;
					else if(TvAppCanClose(win))TvClose(win);
				}
			if(mode==8)
			{
				if(evY==tvH-1)TvStatusPress(ctl);
			}
			return;
		}
		if(dragMode==3)
		{
			pressedInside=(TvCtlAt(dragWin,evX,evY)==dragCtl);
			return;
		}
		if(dragMode==7)
		{
			pressedInside=(TvFramePart(dragWin,evX,evY)==dragCtl);
			return;
		}
		if(dragMode==8)
		{
			pressedInside=(evY==tvH-1)&&(TvStatusAt(evX)==dragCtl);
			return;
		}
		if(dragMode==5)
		{
			TvListDragThumb(dragWin,dragCtl,evY);
			return;
		}
		if(dragMode==6)
		{
			TvSliderSet(dragWin,dragCtl,TvSliderAt(dragWin,dragCtl,evX));
			return;
		}
		TWin& t=tvWin[dragWin];
		if(dragMode==4)
		{
			TvAppMouse(dragWin,EV_MDRAG,evX-t.x,evY-t.y);
			return;
		}
		if(dragMode==1)
		{
			if(t.snapped)
			{
				// dragged away from its edge: its own size again, under the pointer
				t.snapped=0;
				t.w=t.sw;
				t.h=t.sh;
				if(dragDX>=t.w-6)dragDX=t.w/2;
			}
			if(t.zoomed&&tvSnap)
			{
				// a zoomed window likewise
				t.zoomed=0;
				t.w=t.zw;
				t.h=t.zh;
				if(dragDX>=t.w-6)dragDX=t.w/2;
			}
			t.x=evX-dragDX;
			t.y=evY-dragDY;
			tvSnapShow=0;
			if(tvSnap&&(t.flags&WF_RESIZE))tvSnapShow=TvSnapSide(evX,evY);
			if(t.y<1)t.y=1;
			if(t.y>tvH-2)t.y=tvH-2;
			if(t.x>tvW-4)t.x=tvW-4;
			if(t.x<4-t.w)t.x=4-t.w;
		}
		else if(dragMode==2)
		{
			// dragCtl: the edges that move, 1 left, 2 right, 4 bottom
			if(dragCtl&2)t.w=evX+dragDX-t.x+1;
			if(dragCtl&4)t.h=evY+dragDY-t.y+1;
			if(dragCtl&1)
			{
				// the right edge stays
				int right=t.x+t.w-1;
				int nx=evX+dragDX;
				if(nx>right-15)nx=right-15;
				t.w=right-nx+1;
				t.x=nx;
			}
			int mw=16;
			int mh=5;
			if(t.flags&WF_DIALOG)
			{
				mw=t.mw;
				mh=t.mh;
			}
			if(t.w<mw)
			{
				if(dragCtl&1)t.x=t.x+t.w-mw;
				t.w=mw;
			}
			if(t.h<mh)t.h=mh;
			t.snapped=0;
			if(t.flags&WF_DIALOG)TvDlgLayout(dragWin,dragW,dragH);
			dragW=t.w;
			dragH=t.h;
		}
		t.zoomed=0;
		return;
	}
	if(ev==EV_MUP)
	{
		if(menuOpen>=0)TvMenuMouse(ev);
		return;
	}
	int top=TvTop();
	int modal=0;
	if(top>=0)modal=tvWin[top].modal;
	if(!modal)
		if(TvMenuMouse(ev))
			return;
	if(ev!=EV_MDOWN)
		return;
	tvDirty=1;
	if(evBtn==2)
	{
		// a right click asks the window under it for a context menu
		if(evY==tvH-1)return;
		int win=TvWinAt(evX,evY);
		if(win<0)
		{
			if(!modal)
				if(tvDeskPopup>=0)TvOpenPopup(tvDeskPopup,evX,evY);
			return;
		}
		if(modal)
			if(win!=top)return;
		TvToFront(win);
		TWin& t=tvWin[win];
		int rx=evX-t.x;
		int ry=evY-t.y;
		if((rx>0)&&(ry>0)&&(rx<t.w-1)&&(ry<t.h-1))
			TvAppMouse(win,EV_RDOWN,rx,ry);
		return;
	}
	if(evY==tvH-1)
	{
		int item=TvStatusAt(evX);
		if(item>=0)
			if(modal)
				if(tvStatus[item].cmd!=0)item=-1;
		if(item>=0)
		{
			dragMode=8;
			dragCtl=item;
			dragWin=-1;
			pressedInside=1;
		}
		return;
	}
	int win=TvWinAt(evX,evY);
	if(win<0)return;
	if(modal)
		if(win!=top)return;
	TvToFront(win);
	TWin& t=tvWin[win];
	int rx=evX-t.x;
	int ry=evY-t.y;
	if(ry==0)
	{
		int part=TvFramePart(win,evX,evY);
		if(part>0)
		{
			dragMode=7;
			dragWin=win;
			dragCtl=part;
			pressedInside=1;
			return;
		}
		// a double click on the title zooms the window, or puts it back
		int now=term_ms();
		if((t.flags&WF_RESIZE)&&(tvTitleWin==win)&&(now-tvTitleMs<400))
		{
			tvTitleWin=-1;
			TvZoom(win);
			return;
		}
		tvTitleWin=win;
		tvTitleMs=now;
		dragWin=win;
		dragMode=1;
		dragDX=rx;
		dragDY=ry;
		return;
	}
	// a resize handle, where one shows: a scroll bar or text the application put
	// on the frame over it keeps its clicks
	int edges=TvResizePart(win,rx,ry);
	if(edges>0)
	{
		int g=tvCh[evY*TV_MAXW+evX];
		if((g==G_HORZ)||(g==G_VERT)||(g==G_BL)||(g==G_BR))
		{
			dragWin=win;
			dragMode=2;
			dragCtl=edges;
			// how far the edges are from the pointer, so that they do not jump
			dragDX=t.x+t.w-1-evX;
			if(edges&1)dragDX=t.x-evX;
			dragDY=t.y+t.h-1-evY;
			if((t.flags&WF_DIALOG)&&(t.mw==0))
			{
				t.mw=t.w;
				t.mh=t.h;
				TvDlgAnchors(win);
			}
			dragW=t.w;
			dragH=t.h;
			return;
		}
	}
	int c=TvCtlAt(win,evX,evY);
	if(c>=0)
	{
		TvCtlMouseDown(win,c,evX,evY);
		return;
	}
	TvAppMouse(win,EV_MDOWN,rx,ry);
}

// A key for the capture window of TvKeysDialog: it ends the window unless the
// desktop keeps the key, which the window then says.
void TvCaptureKey(int key)
{
	TWin& t=tvWin[tvCapWin];
	if(key==K_ESC)
	{
		t.result=CM_CANCEL;
		return;
	}
	int chord=TvChordOf(key,evMod);
	if(chord<=0)return;
	char why[60];
	if(TvKeyReserved(chord,&why[0],60))
	{
		char nm[32];
		TvKeyName(chord,&nm[0],32);
		snprintf(&tvCtl[tvCapMsg].text[0],200,"Not %s: %s",&nm[0],&why[0]);
		return;
	}
	tvCapKey=chord;
	t.result=CM_OK;
}

void TvKey()
{
	int key=evKey;
	tvDirty=1;
	if(tvCapWin>=0)
		if(TvTop()==tvCapWin)
		{
			TvCaptureKey(key);
			return;
		}
	if(comboCtl>=0)
	{
		TvComboKey(key);
		return;
	}
	if(menuOpen>=0)
	{
		TvMenuKey(key);
		return;
	}
	int top=TvTop();
	int modal=0;
	if(top>=0)modal=tvWin[top].modal;
	if(!modal)
	{
		if((key==K_MENU)||((key==K_F10)&&(evMod&MOD_SHIFT)))
		{
			if(top>=0)TvAppMouse(top,EV_RDOWN,-1,-1);
			else if(tvDeskPopup>=0)TvOpenPopup(tvDeskPopup,-1,-1);
			return;
		}
		if((key==tvMenuKey)&&!(evMod&MOD_SHIFT))
		{
			TvOpenMenu(0);
			return;
		}
		if(key>K_ALT)
		{
			int letter=key-K_ALT;
			for(int i=0;i<tvNMenu;i++)
				if(HotChar(&tvMenu[i].title[0])==letter)
				{
					TvOpenMenu(i);
					return;
				}
			if((letter>='1')&&(letter<='9'))
			{
				for(int i=0;i<TV_MAXWIN;i++)
					if(tvWin[i].used)
						if(tvWin[i].num==letter-'0')
						{
							TvToFront(i);
							return;
						}
			}
		}
		// a window that is taking typed text (as a search) sees keys before the map
		if((tvKeyGrab>=0)&&(tvKeyGrab==top))
			if(TvAppKey(top,key))return;
		int kc=TvKeyFind(TvKeyCtxNow(),TvChordOf(key,evMod));
		if(kc>=0)
		{
			TvCommand(tvKc[kc].cmd);
			return;
		}
		for(int i=0;i<tvNStatus;i++)
			if((tvStatus[i].cmd!=0)&&(tvStatus[i].key!=0)&&(tvStatus[i].key==key))
			{
				TvCommand(tvStatus[i].cmd);
				return;
			}
		for(int i=0;i<tvNItem;i++)
			if((tvItem[i].key!=0)&&(tvItem[i].key==key))
			{
				TvCommand(tvItem[i].cmd);
				return;
			}
	}
	if(top<0)return;
	TWin& t=tvWin[top];
	if(TvAppKey(top,key))return;
	if(TvDialogKey(top,key))return;
	if(key==K_ESC)
	{
		if(t.modal)t.result=CM_CANCEL;
		else if(t.flags&WF_DIALOG)TvClose(top);
	}
}

void TvCheckSize()
{
	int w=0;
	int h=0;
#ifdef TV_GFX
	w=GfxCols();
	h=GfxRows();
#endif
#ifndef TV_GFX
	w=term_cols();
	h=term_rows();
#endif
	if(w>TV_MAXW)w=TV_MAXW;
	if(h>TV_MAXH)h=TV_MAXH;
	if((w==tvW)&&(h==tvH))return;
	tvW=w;
	tvH=h;
	for(int i=0;i<TV_CELLS;i++)
		tvPrevCh[i]=-1;
	for(int i=0;i<TV_MAXWIN;i++)
	{
		if(tvWin[i].used)
		{
			TWin& t=tvWin[i];
			if(t.zoomed)
			{
				t.w=tvW;
				t.h=tvH-2;
			}
			if(t.snapped)TvSnapPlace(i);
			if(t.y>tvH-2)t.y=tvH-2;
			if(t.x>tvW-4)t.x=tvW-4;
		}
	}
#ifndef TV_GFX
	OutStr("\x1b[0m\x1b[2J");
#endif
	tvDirty=1;
}

// Pasted text goes to the application or else, up to the first line end, to a field.
void TvPasteEvent()
{
	tvDirty=1;
	if((menuOpen>=0)||(comboCtl>=0))return;
	int top=TvTop();
	if(top<0)return;
	if(TvAppPaste(top,tvPaste,tvPasteN))return;
	int f=tvWin[top].focus;
	if(f<0)return;
	if(tvCtl[f].type!=C_INPUT)return;
	int n=0;
	while(n<tvPasteN)
	{
		int ch=tvPaste[n];
		if((ch==10)||(ch==13))break;
		n++;
	}
	TvInputInsert(tvCtl[f],tvPaste,n);
}

// Runs until the program quits or, with stopWin>=0, until that modal window has a result.
int TvMessage(char* title, char* text, int askYesNo);

// A dialog that stays open without TvExec is a window like the others: it gets a
// number, or is closed when TV_MAXNUM windows are open already.
void TvNumberWindows()
{
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used&&!tvWin[i].modal&&(tvWin[i].num==0))
		{
			int n=TvFreeNum(i);
			if((n==0)||(TvOpenCount()>TV_MAXNUM))
			{
				TvClose(i);
				TvMessage("Windows","Too many windows are open.",0);
			}
			else
			{
				tvWin[i].num=n;
				tvDirty=1;
			}
		}
}

int TvRun(int stopWin)
{
	int behind=0;
	while(tvRunning)
	{
		TvNumberWindows();
		if(stopWin>=0)
			if(tvWin[stopWin].result!=0)
				return tvWin[stopWin].result;
		// while keys are queued up, catch up on them first and redraw now and then
		if(tvDirty&&!tvScreenTaken)
		{
			behind++;
			int pending=0;
#ifdef TV_GFX
			pending=GfxPending();
#endif
#ifndef TV_GFX
			pending=term_pending();
#endif
			if((behind>=16)||!pending)
			{
				TvRedraw();
				behind=0;
			}
		}
		int wait=200;
		if(tvBlinkUsed)
		{
			// until what blinks is to change
			int t=term_ms()-tvLastInput;
			if(t<0)t=0;
			int left=530-t%530;
			if(left<wait)wait=left;
		}
		if(tvTickMs>0)
		{
			int left=tvNextTick-term_ms();
			if(left<0)left=0;
			if(left<wait)wait=left;
		}
		TvReadEvent(wait);
		if((evType!=EV_NONE)&&(evType!=EV_MUP)&&(evType!=EV_MDRAG)&&(evType!=EV_MMOVE))
		{
			tvLastInput=term_ms();
			if(tvScreenTaken)
			{
				tvScreenTaken=0;
				tvDirty=1;
				evType=EV_NONE;
			}
		}
		if(evType==EV_NONE)
		{
			int sec=term_time(2);
			if(sec!=tvClockSec)
			{
				tvClockSec=sec;
				tvDirty=1;
			}
			if(tvBlinkUsed&&(TvBlinkPhase()!=tvBlinkDrawn))tvDirty=1;
			TvCheckSize();
		}
		else if(evType==EV_KEY)
			TvKey();
		else if(evType==EV_PASTE)
			TvPasteEvent();
		else
			TvMouse();
		if(tvTickMs>0)
		{
			int now=term_ms();
			if(now>=tvNextTick)
			{
				tvNextTick=now+tvTickMs;
				TvAppTick();
			}
		}
	}
	return 0;
}

// Runs a window as a modal dialog and returns the command that ended it.
// The window stays open so the caller can read its controls, then TvClose it.
int TvExec(int win)
{
	tvWin[win].modal=1;
	tvWin[win].num=0;
	tvWin[win].result=0;
	TvToFront(win);
	int res=TvRun(win);
	if(res==CM_OK)TvHistKeep(win);
	return res;
}

// Window > List: every window, front first, with its number and a * for unsaved
// changes. Switch brings one to the front; Close closes it as its close box would.
void TvWinList()
{
	int win=TvNewCentered(W_WINLIST,"Windows",56,18,WF_DIALOG);
	if(win<0)return;
	TvAdd(win,C_LABEL,3,2,10,1,"~W~indows",0);
	int lst=TvAdd(win,C_LIST,3,3,34,13,"",0);
	tvCtl[lst].virt=1;
	int b=TvAdd(win,C_BUTTON,40,3,13,2,"~S~witch",CM_OK);
	tvCtl[b].isDefault=1;
	TvAdd(win,C_BUTTON,40,6,13,2,"~C~lose",CM_CLOSE);
	TvAdd(win,C_BUTTON,40,9,13,2,"Cancel",CM_CANCEL);
	tvWin[win].focus=lst;
	while(tvRunning)
	{
		TvWinListFill(win);
		tvCtl[lst].count=tvWlN;
		if(tvCtl[lst].val>=tvWlN)tvCtl[lst].val=tvWlN-1;
		if(tvCtl[lst].val<0)tvCtl[lst].val=0;
		int res=TvExec(win);
		int pick=-1;
		if(tvWlN>0)pick=tvWlWin[tvCtl[lst].val];
		if((res==CM_CLOSE)&&(pick>=0))
		{
			tvWin[win].focus=lst;
			if(TvAppCanClose(pick))TvClose(pick);
			TvToFront(win);
		}
		else
		{
			TvClose(win);
			if((res==CM_OK)&&(pick>=0))TvToFront(pick);
			return;
		}
	}
	TvClose(win);
}

// ---------------------------------------------------------------- keys dialog
// Options > Keyboard: every command of the map by context, with its keys. Set
// replaces a command's keys with one pressed, Add adds one, Remove takes the
// selected command's keys away, Default puts its own back. ! marks a key another
// command of the same context has too, ? one that a nearer context uses for
// something else; the line below the list says which.

#define W_KEYS 1001
#define W_KEYCAP 1002
#define CM_KSET 41
#define CM_KADD 42
#define CM_KDEL 43
#define CM_KDEF 44
#define CM_KALL 45

int tvKrRow[TV_MAXKC+TV_MAXKX];  // the list's rows: a command, or -1-x for context x's title
int tvKrN=0;
int tvKrList=-1;                  // the list control

void TvKeysRows()
{
	tvKrN=0;
	for(int x=0;x<tvNKx;x++)
	{
		tvKrRow[tvKrN]=-1-x;
		tvKrN++;
		for(int i=0;i<tvNKc;i++)
			if(tvKc[i].ctx==tvKx[x].ctx)
			{
				tvKrRow[tvKrN]=i;
				tvKrN++;
			}
	}
}

// The keys of command i, as "F6, Shift+F6".
void TvKeysOf(int i, char* out, int max)
{
	out[0]=0;
	int o=0;
	for(int k=0;k<3;k++)
		if(tvKc[i].key[k]!=0)
		{
			char nm[32];
			TvKeyName(tvKc[i].key[k],&nm[0],32);
			if(o>0)o=TvKAdd(out,o,max,", ");
			o=TvKAdd(out,o,max,&nm[0]);
		}
}

void TvKeysItem(int r, char* out, int max)
{
	int i=tvKrRow[r];
	if(i<0)
	{
		snprintf(out,max,"\xe2\x94\x80\xe2\x94\x80 %s",&tvKx[-1-i].name[0]);
		return;
	}
	char mark=' ';
	int j=0;
	for(int k=0;k<3;k++)
	{
		int c=TvKeyClash(i,k,j);
		if(c==1)mark='!';
		if((c==2)&&(mark==' '))mark='?';
	}
	char keys[80];
	TvKeysOf(i,&keys[0],80);
	snprintf(out,max,"%c %-30s %s",mark,&tvKc[i].name[0],&keys[0]);
}

char* TvKxName(int ctx)
{
	int x=TvKxFind(ctx);
	if(x<0)return "?";
	return &tvKx[x].name[0];
}

// The line under the list, about the selected row.
void TvKeysDrawInfo(int win)
{
	TWin& t=tvWin[win];
	if((tvKrList<0)||(tvKrN==0))return;
	int r=tvCtl[tvKrList].val;
	if((r<0)||(r>=tvKrN))return;
	char s[160];
	int i=tvKrRow[r];
	snprintf(&s[0],160,"Enter or Set: press a new key; Add: one more; Remove: none");
	if(i<0)
	{
		TKeyCtx& x=tvKx[-1-i];
		if(x.ctx!=TV_ST_ALL)
			snprintf(&s[0],160,"Keys not found here are looked for in %s",TvKxName(x.parent));
	}
	else
	{
		for(int k=2;k>=0;k--)
		{
			int j=0;
			int c=TvKeyClash(i,k,j);
			if(c==0)continue;
			char nm[32];
			TvKeyName(tvKc[i].key[k],&nm[0],32);
			if(c==1)snprintf(&s[0],160,"! %s is %s here too",&nm[0],&tvKc[j].name[0]);
			else if(TvKeyUnder(tvKc[i].ctx,tvKc[j].ctx))
				snprintf(&s[0],160,"? %s is %s in %s",&nm[0],&tvKc[j].name[0],TvKxName(tvKc[j].ctx));
			else snprintf(&s[0],160,"? %s here hides %s of %s",&nm[0],&tvKc[j].name[0],TvKxName(tvKc[j].ctx));
		}
	}
	TvFill(t.x+2,t.y+t.h-2,t.w-4,1,' ',A_DLG);
	TvTextN(t.x+3,t.y+t.h-2,&s[0],A_DLG,t.w-6);
}

// Waits for a key for command i; returns it, or 0 if cancelled.
int TvKeyCapture(int i)
{
	int win=TvNewCentered(W_KEYCAP,"Press a key",52,10,WF_DIALOG);
	if(win<0)return 0;
	char s[80];
	snprintf(&s[0],80,"The new key for %s",&tvKc[i].name[0]);
	TvAdd(win,C_LABEL,3,2,46,1,&s[0],0);
	TvAdd(win,C_LABEL,3,3,46,1,"(Esc cancels)",0);
	tvCapMsg=TvAdd(win,C_LABEL,3,5,46,1,"",0);
	TvAdd(win,C_BUTTON,19,7,12,2,"Cancel",CM_CANCEL);
	tvCapWin=win;
	tvCapKey=0;
	int res=TvExec(win);
	tvCapWin=-1;
	TvClose(win);
	if(res!=CM_OK)return 0;
	return tvCapKey;
}

void TvKeysDialog()
{
	if(tvNKc==0)return;
	int w=78;
	if(w>tvW)w=tvW;
	int h=24;
	if(h>tvH-2)h=tvH-2;
	int win=TvNewCentered(W_KEYS,"Keyboard",w,h,WF_DIALOG);
	if(win<0)return;
	int bx=w-17;
	TvAdd(win,C_LABEL,3,1,20,1,"~C~ommands",0);
	tvKrList=TvAdd(win,C_LIST,3,2,bx-4,h-5,"",0);
	tvCtl[tvKrList].virt=1;
	int b=TvAdd(win,C_BUTTON,bx,2,14,2,"~S~et...",CM_KSET);
	tvCtl[b].isDefault=1;
	TvAdd(win,C_BUTTON,bx,4,14,2,"~A~dd...",CM_KADD);
	TvAdd(win,C_BUTTON,bx,6,14,2,"~R~emove",CM_KDEL);
	TvAdd(win,C_BUTTON,bx,8,14,2,"~D~efault",CM_KDEF);
	TvAdd(win,C_BUTTON,bx,10,14,2,"All defa~u~lt",CM_KALL);
	TvAdd(win,C_BUTTON,bx,h-7,14,2,"O~K~",CM_OK);
	TvAdd(win,C_BUTTON,bx,h-5,14,2,"Cancel",CM_CANCEL);
	tvWin[win].focus=tvKrList;
	// for Cancel
	int* keep=malloc(TV_MAXKC*3*4);
	for(int i=0;i<tvNKc;i++)
		for(int k=0;k<3;k++)
			keep[i*3+k]=tvKc[i].key[k];
	TvKeysRows();
	tvCtl[tvKrList].count=tvKrN;
	tvCtl[tvKrList].val=1;
	while(tvRunning)
	{
		int res=TvExec(win);
		tvWin[win].focus=tvKrList;
		int r=tvCtl[tvKrList].val;
		int i=-1;
		if((r>=0)&&(r<tvKrN))i=tvKrRow[r];
		if((res==CM_OK)||(res==CM_CANCEL)||(res==0))
		{
			if(res!=CM_OK)
			{
				for(int x=0;x<tvNKc;x++)
					for(int k=0;k<3;k++)
						tvKc[x].key[k]=keep[x*3+k];
			}
			else TvKeysSave();
			break;
		}
		if(res==CM_KALL)
		{
			if(TvMessage("Keyboard","Put every key back as it was at first?",1)==CM_YES)
				for(int x=0;x<tvNKc;x++)
					for(int k=0;k<3;k++)
						tvKc[x].key[k]=tvKc[x].def[k];
			continue;
		}
		if(i<0)continue;
		TKeyCmd& c=tvKc[i];
		if(res==CM_KDEL)
		{
			for(int k=0;k<3;k++)
				c.key[k]=0;
		}
		else if(res==CM_KDEF)
		{
			for(int k=0;k<3;k++)
				c.key[k]=c.def[k];
		}
		else if((res==CM_KSET)||(res==CM_KADD))
		{
			int got=TvKeyCapture(i);
			if(got!=0)
			{
				if(res==CM_KSET)
				{
					c.key[0]=got;
					c.key[1]=0;
					c.key[2]=0;
				}
				else
				{
					int have=0;
					for(int k=0;k<3;k++)
						if(c.key[k]==got)have=1;
					if(!have)
					{
						// the new key goes last; with three already the last one gives way
						int k=0;
						while((k<2)&&(c.key[k]!=0))k++;
						c.key[k]=got;
					}
				}
			}
		}
	}
	free(keep);
	tvKrList=-1;
	TvClose(win);
}

int TvLineCount(char* s)
{
	int n=1;
	int i=0;
	while(s[i]!=0)
	{
		if(s[i]==10)n++;
		i++;
	}
	return n;
}

// Shows a message with a row of buttons, given as "~Y~es|~N~o", at row y or centred if
// y<0. Returns the number of the button pressed, or -1 for Esc or the close box.
int TvChooseAt(char* title, char* text, char* labels, int y)
{
	int lines=TvLineCount(text);
	int longest=0;
	int cur=0;
	int i=0;
	while(text[i]!=0)
	{
		if(text[i]==10)
		{
			if(cur>longest)longest=cur;
			cur=0;
		}
		else
		{
			// count characters, not bytes
			int c=text[i];
			if((c&0xC0)!=0x80)cur++;
		}
		i++;
	}
	if(cur>longest)longest=cur;
	int count=TvItemCount(labels);
	char lbl[32];
	int bw=4;
	for(int k=0;k<count;k++)
	{
		TvItemAt(labels,k,&lbl[0],32);
		int l=HotLen(&lbl[0])+4;
		if(l>bw)bw=l;
	}
	int rowW=count*(bw+2)-1;
	int w=longest+6;
	if(w<rowW+4)w=rowW+4;
	if(w<30)w=30;
	if(w>tvW)w=tvW;
	int h=lines+6;
	int win=TvNewCentered(0,title,w,h,WF_DIALOG);
	if(win<0)return -1;
	if(y>=0)tvWin[win].y=y;
	// one label per line
	char buf[200];
	int line=0;
	int o=0;
	i=0;
	while(true)
	{
		int c=text[i];
		if((c==0)||(c==10))
		{
			buf[o]=0;
			int l=HotLen(&buf[0]);
			TvAdd(win,C_LABEL,(w-l)/2,2+line,l,1,&buf[0],0);
			line++;
			o=0;
			if(c==0)break;
		}
		else if(o<197)
		{
			// a label takes ~ for the hot colour: a tilde of the text is doubled
			buf[o]=c;
			o++;
			if(c=='~')
			{
				buf[o]=c;
				o++;
			}
		}
		i++;
	}
	int bx=(w-rowW)/2;
	for(int k=0;k<count;k++)
	{
		TvItemAt(labels,k,&lbl[0],32);
		int b=TvAdd(win,C_BUTTON,bx+k*(bw+2),h-3,bw,2,&lbl[0],CM_USER+k);
		if(k==0)tvCtl[b].isDefault=1;
	}
	int r=TvExec(win);
	TvClose(win);
	if(r>=CM_USER)return r-CM_USER;
	return -1;
}

int TvChoose(char* title, char* text, char* labels)
{
	return TvChooseAt(title,text,labels,-1);
}

// Shows a message with one or two buttons. Returns CM_OK, CM_YES, CM_NO or CM_CANCEL.
int TvMessage(char* title, char* text, int askYesNo)
{
	if(askYesNo)
	{
		int r=TvChoose(title,text,"~Y~es|~N~o");
		if(r==0)return CM_YES;
		if(r==1)return CM_NO;
		return CM_CANCEL;
	}
	if(TvChoose(title,text,"O~K~")==0)return CM_OK;
	return CM_CANCEL;
}

void TvInit()
{
	for(int h=0;h<TV_HISTS;h++)
		tvHistN[h]=0;
	tvVga[0]=0;
	tvVga[1]=4;
	tvVga[2]=2;
	tvVga[3]=6;
	tvVga[4]=1;
	tvVga[5]=5;
	tvVga[6]=3;
	tvVga[7]=7;
	for(int i=0;i<TV_MAXWIN;i++)
	{
		tvWin[i].used=0;
		tvWinDirty[i]=0;
	}
	for(int i=0;i<TV_MAXCTL;i++)
		tvCtl[i].used=0;
	for(int i=0;i<TV_CELLS;i++)
	{
		tvCh[i]=' ';
		tvAt[i]=0;
		tvPrevCh[i]=-1;
		tvPrevAt[i]=-1;
	}
	tvPaste=malloc(TV_PASTEMAX+1);
	TvSetTheme(TH_CLASSIC);
	TvInitRgb256();
	tvLastInput=term_ms();
#ifdef TV_GFX
	TvNeedDisplay();
	GfxInit();
	tvW=GfxCols();
	tvH=GfxRows();
	return;
#endif
	tvTrueColor=term_truecolor();
	char colors[8];
	if(run_env("TV_COLORS",&colors[0],8)&&(colors[0]=='1')&&(colors[1]=='6')&&(colors[2]==0))
	{
		tvColors16=1;
		tvTrueColor=0;
	}
	char term[40];
	if(run_env("TERM",&term[0],40))
		if((term[0]=='l')&&(term[1]=='i')&&(term[2]=='n')&&(term[3]=='u')&&(term[4]=='x'))tvUnder=0;
	char under[8];
	if(run_env("TV_UNDERLINE",&under[0],8))
	{
		if(under[0]=='0')tvUnder=0;
		if(under[0]=='1')tvUnder=1;
	}
	tvW=term_cols();
	tvH=term_rows();
	if(tvW>TV_MAXW)tvW=TV_MAXW;
	if(tvH>TV_MAXH)tvH=TV_MAXH;
	// alternate screen, no autowrap, hidden cursor, mouse buttons and drags in SGR form, bracketed paste
	OutStr("\x1b[?1049h\x1b[?7l\x1b[?25l\x1b[?1000h\x1b[?1002h\x1b[?1006h\x1b[?2004h\x1b=\x1b[0m\x1b[2J");
	if(tvHover)OutStr("\x1b[?1003h");
	OutFlush();
}

// Has the terminal report every move of the pointer as well (EV_MMOVE: evX, evY
// follow it), for a program that shows things while the pointer is over them; 0
// goes back to buttons and drags. A graphic window always knows where the pointer is.

void TvHover(int on)
{
	if(on)on=1;
	if(on==tvHover)return;
	tvHover=on;
#ifdef TV_GFX
	return;
#endif
	if(on)OutStr("\x1b[?1003h");
	else OutStr("\x1b[?1003l\x1b[?1002h");
	OutFlush();
}

void TvDone()
{
#ifdef TV_GFX
	return;
#endif
	OutStr("\x1b>\x1b[?2004l\x1b[?1006l\x1b[?1003l\x1b[?1002l\x1b[?1000l\x1b[?7h\x1b[?25h\x1b[0m\x1b[?1049l");
	if(tvCurShape)OutStr("\x1b[0 q");
	tvCurShape=0;
	OutFlush();
	term_close();
}

// Gives the terminal back for a while, as TvDone does, so that another program can
// use it; TvResume takes it again and draws everything anew. Both do nothing in a
// graphic window.
void TvSuspend()
{
	TvDone();
}

// Takes the alternate screen again and has everything drawn anew.
void TvRetake()
{
	OutStr("\x1b[?1049h\x1b[?7l\x1b[?25l\x1b[?1000h\x1b[?1002h\x1b[?1006h\x1b[?2004h\x1b=\x1b[0m\x1b[2J");
	if(tvHover)OutStr("\x1b[?1003h");
	OutFlush();
	for(int i=0;i<TV_CELLS;i++)
	{
		tvPrevCh[i]=-1;
		tvPrevAt[i]=-1;
	}
	tvCurShown=0;
	tvDirty=1;
	TvCheckSize();
}

void TvResume()
{
#ifdef TV_GFX
	return;
#endif
	term_open();
	TvRetake();
}

// Shows the terminal's own screen (what was there before the program started, and
// what programs run meanwhile wrote) until a key is pressed, then the desktop again.
// The terminal keeps that screen behind the alternate one, so nothing has to be
// recorded; the mouse is let go so that its wheel can scroll the terminal. Does
// nothing in a graphic window.
void TvPeekScreen()
{
#ifdef TV_GFX
	return;
#endif
	OutStr("\x1b[?2004l\x1b[?1006l\x1b[?1003l\x1b[?1002l\x1b[?1000l\x1b[?7h\x1b[0m\x1b[?1049l\x1b[?25h");
	if(tvCurShape)OutStr("\x1b[0 q");
	tvCurShape=0;
	OutFlush();
	int c=-1;
	while(c<0)c=term_read(1000);
	// the rest of a key's sequence (arrows, F keys) goes too
	while(c>=0)c=term_read(30);
	TvRetake();
}

#endif // TV_H
