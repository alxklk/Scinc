// More cursors in the editor of ../tui/tvedit.h, without a terminal: the program
// makes editor windows, gives them keys and commands as tv.h would, and checks the
// text and the cursors after each step. See multicursor.md.
#include <stdio.h>
#define TERM_DL "../tui/term_dl"
#include "../tui/tv.h"
#include "../tui/tvapp.h"
#include "../tui/tvedit.h"

int RunSaveAs(int win){return 0;}

int win=-1;
int fails=0;
int checks=0;
char got[2000];

// A new window with these lines, | between them; the cursor at the start.
void Load(char* text)
{
	if(win>=0)
	{
		EdClosed(win);
		TvClose(win);
	}
	win=NewViewer("test");
	TWin& t=tvWin[win];
	char line[200];
	int n=0;
	int len=StrLen(text);
	for(int i=0;i<=len;i++)
	{
		int c=text[i];
		if((c=='|')||(c==0))
		{
			line[n]=0;
			VwAddLine(t,&line[0]);
			n=0;
		}
		else
		{
			line[n]=c;
			n++;
		}
	}
	EdSetCursor(win,0,0);
}

// The text, | between lines.
char* Text()
{
	TWin& t=tvWin[win];
	int o=0;
	for(int y=0;y<t.d;y++)
	{
		int p=vwLine[t.c+y];
		for(int k=0;k<vwLen[t.c+y];k++)
		{
			got[o]=vwText[p+k];
			o++;
		}
		if(y<t.d-1)
		{
			got[o]='|';
			o++;
		}
	}
	got[o]=0;
	return &got[0];
}

// The cursors in the order of the text, as y:x, with the selected text in [ ] and *
// for the window's own.
char curs[2000];

char* Cursors()
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int m=edCurN[win];
	int o=0;
	curs[0]=0;
	int pr=0;
	if(m>0)pr=EdCurRank(win);
	for(int r=0;r<=m;r++)
	{
		int y=0;
		int x=0;
		int sel=0;
		int y1=0;
		int x1=0;
		int y2=0;
		int x2=0;
		int own=(r==pr);
		if(own)
		{
			y=e.cy;
			x=e.cx;
			sel=e.sel;
			if(sel)
			{
				EdSelRange(e);
				y1=edY1;
				x1=edX1;
				y2=edY2;
				x2=edX2;
			}
		}
		else
		{
			int s=EdCurSlot(r,m,pr);
			int* c=edCur[win];
			y=c[s*CU_SIZE+CU_Y];
			x=c[s*CU_SIZE+CU_X];
			sel=c[s*CU_SIZE+CU_SEL];
			EdCurSpan(c,s*CU_SIZE);
			y1=cuY1;
			x1=cuX1;
			y2=cuY2;
			x2=cuX2;
		}
		if(r>0)
		{
			curs[o]=' ';
			o++;
		}
		if(own)
		{
			curs[o]='*';
			o++;
		}
		o=o+snprintf(&curs[o],40,"%i:%i",y,x);
		if(sel)
		{
			curs[o]='[';
			o++;
			if(y1==y2)
			{
				int p=vwLine[t.c+y1];
				for(int k=x1;k<x2;k++)
				{
					curs[o]=vwText[p+k];
					o++;
				}
			}
			else
			{
				o=o+snprintf(&curs[o],40,"%i:%i-%i:%i",y1,x1,y2,x2);
			}
			curs[o]=']';
			o++;
		}
	}
	curs[o]=0;
	return &curs[0];
}

int Same(char* a, char* b)
{
	int i=0;
	while(a[i]==b[i])
	{
		if(a[i]==0)return 1;
		i++;
	}
	return 0;
}

void Check(char* what, char* have, char* want)
{
	checks++;
	if(Same(have,want))
	{
		printf("ok    %s: %s\n",what,have);
		return;
	}
	fails++;
	printf("FAIL  %s: %s (want %s)\n",what,have,want);
}

void Key(int key, int mod)
{
	evMod=mod;
	evUtfN=0;
	ViewerKey(win,key);
	evMod=0;
}

void Type(char* s)
{
	int i=0;
	while(s[i]!=0)
	{
		Key(s[i],0);
		i++;
	}
}

void Cmd(int cmd)
{
	evMod=0;
	EdCommand(cmd);
}

// A click with Ctrl at text position y,x (no line numbers, not scrolled).
void CtrlClick(int y, int x)
{
	evMod=MOD_CTRL;
	ViewerMouse(win,EV_MDOWN,x+1,y+1);
	evMod=0;
}

int main()
{
	// what TvStart would set, without a terminal
	tvW=80;
	tvH=25;
	for(int i=0;i<TV_MAXWIN;i++)
		tvWin[i].used=0;
	EdInit();

	Load("abc|def|ghi");
	EdSetCursor(win,0,1);
	Key(K_DOWN,MOD_CTRL|MOD_ALT);
	Key(K_DOWN,MOD_CTRL|MOD_ALT);
	Check("Ctrl+Alt+Down twice",Cursors(),"0:1 1:1 *2:1");
	Type("XY");
	Check("typing at three",Text(),"aXYbc|dXYef|gXYhi");
	Check("cursors after",Cursors(),"0:3 1:3 *2:3");
	Key(K_BACKSPACE,0);
	Check("Backspace",Text(),"aXbc|dXef|gXhi");
	Cmd(CM_UNDO);
	Check("one undo takes the Backspace",Text(),"aXYbc|dXYef|gXYhi");
	Check("undo leaves one cursor",Cursors(),"*0:3");
	Cmd(CM_UNDO);
	Check("and one the typing",Text(),"abc|def|ghi");

	Load("  if(a){|  b;|  c;");
	EdSetCursor(win,0,7);
	Key(K_DOWN,MOD_CTRL|MOD_ALT);
	Key(K_END,0);
	Check("End at each",Cursors(),"0:8 *1:4");
	Key(K_ENTER,0);
	Check("Enter keeps the indentation at each",Text(),"  if(a){|  |  b;|  |  c;");
	Cmd(CM_UNDO);
	Check("one undo",Text(),"  if(a){|  b;|  c;");

	Load("foo bar foo baz foo");
	EdSetCursor(win,0,1);
	Cmd(CM_ADDNEXT);
	Check("Ctrl+D selects the word",Cursors(),"*0:3[foo]");
	Cmd(CM_ADDNEXT);
	Cmd(CM_ADDNEXT);
	Check("then adds the next ones",Cursors(),"0:3[foo] 0:11[foo] *0:19[foo]");
	Cmd(CM_ADDNEXT);
	Check("and no more",Cursors(),"0:3[foo] 0:11[foo] *0:19[foo]");
	Type("Q");
	Check("typing replaces each",Text(),"Q bar Q baz Q");

	Load("ab|abcd|a");
	EdSetCursor(win,0,1);
	Key(K_DOWN,MOD_SHIFT|MOD_ALT);
	Key(K_DOWN,MOD_SHIFT|MOD_ALT);
	Type("#");
	Check("typing on a block",Text(),"a#b|a#bcd|a#");
	Check("a cursor a line",Cursors(),"0:2 1:2 *2:2");
	Key(K_ESC,0);
	Check("Esc leaves one",Cursors(),"*2:2");

	Load("ab|abcdef|a");
	EdSetCursor(win,1,3);
	Key(K_UP,MOD_SHIFT|MOD_ALT);
	Key(K_RIGHT,MOD_SHIFT|MOD_ALT);
	Type("#");
	Check("a block past a line's end",Text(),"ab #|abc#ef|a");
	Cmd(CM_UNDO);
	Check("undone with its spaces",Text(),"ab|abcdef|a");

	Load("ab|cd|ef");
	EdSetCursor(win,0,0);
	CtrlClick(1,1);
	CtrlClick(2,2);
	Check("Ctrl+click adds",Cursors(),"0:0 1:1 *2:2");
	CtrlClick(1,1);
	Check("and takes away",Cursors(),"0:0 *2:2");
	CtrlClick(1,0);
	EdCurPaste(win,"1|2|3",5);
	Check("a paste of other lines goes whole",Text(),"1|2|3ab|1|2|3cd|ef1|2|3");
	Load("ab|cd|ef");
	EdSetCursor(win,0,1);
	CtrlClick(1,1);
	CtrlClick(2,1);
	char three[8];
	snprintf(&three[0],8,"1%c2%c3",10,10);
	EdCurPaste(win,&three[0],5);
	Check("a paste of a line a cursor",Text(),"a1b|c2d|e3f");

	Load("one|two|three");
	EdSetCursor(win,0,0);
	CtrlClick(1,0);
	CtrlClick(2,0);
	Key(K_RIGHT,MOD_SHIFT);
	Key(K_RIGHT,MOD_SHIFT);
	Check("Shift selects at each",Cursors(),"0:2[on] 1:2[tw] *2:2[th]");
	Key(K_DEL,0);
	Check("Delete takes the selections",Text(),"e|o|ree");
	Key(K_END,0);
	Key(K_DEL,0);
	Check("Delete at the line ends joins them",Text(),"eoree");
	Check("and the cursors go with the text",Cursors(),"0:1 0:2 *0:5");
	Key(K_BACKSPACE,0);
	Check("Backspace at each",Text(),"re");
	Check("cursors that meet become one",Cursors(),"0:0 *0:2");
	Key(K_HOME,0);
	Check("and Home makes them one",Cursors(),"*0:0");

	Load("a|b|c|d");
	EdSetCursor(win,0,0);
	Key(K_DOWN,MOD_SHIFT);
	Key(K_DOWN,MOD_SHIFT);
	Key(K_RIGHT,MOD_SHIFT);
	Cmd(CM_CURSLINES);
	Check("Cursors on lines",Cursors(),"0:1 1:1 *2:1");
	Type(";");
	Check("typing at their ends",Text(),"a;|b;|c;|d");
	Key(K_TAB,0);
	Check("Tab types a tab at each",Text(),"a;\t|b;\t|c;\t|d");
	Key(K_BTAB,0);
	Check("Shift+Tab unindents each line once",Text(),"a;\t|b;\t|c;\t|d");

	Load("x|y|z");
	EdSetCursor(win,0,0);
	CtrlClick(1,0);
	CtrlClick(2,0);
	Key(K_TAB,0);
	Key(K_BTAB,0);
	Check("Shift+Tab on lines that start with tabs",Text(),"x|y|z");

	Load("abcd|ab|abcd");
	EdSetCursor(win,0,3);
	CtrlClick(1,1);
	Key(K_DOWN,0);
	Key(K_DOWN,0);
	Check("Down keeps each cursor's column",Cursors(),"*2:1 2:3");

	Load("abcd|efgh");
	EdSetCursor(win,0,1);
	Key(K_DOWN,MOD_CTRL|MOD_ALT);
	Key(K_INS,0);
	Type("XY");
	Check("Ins: typing overwrites at each",Text(),"aXYd|eXYh");
	Key(K_END,0);
	Type("Z");
	Check("and adds at the line ends",Text(),"aXYdZ|eXYhZ");
	Cmd(CM_UNDO);
	Check("undo",Text(),"aXYd|eXYh");
	Cmd(CM_UNDO);
	Check("undo the overwriting",Text(),"abcd|efgh");
	Key(K_INS,0);
	EdSetCursor(win,0,1);
	Type("-");
	Check("Ins again: inserting",Text(),"a-bcd|efgh");

	Load("aa|bb|cc");
	EdSetCursor(win,0,1);
	CtrlClick(2,1);
	ViewerMouse(win,EV_MDOWN,2,2);
	Check("a plain click leaves one",Cursors(),"*1:1");

	printf("%i checks, %i failed\n",checks,fails);
	return fails;
}
