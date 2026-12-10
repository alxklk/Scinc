// A multi-window text editor on top of tv.h, with C/C++ syntax colours, undo, a
// clipboard, search and replace. Windows of type W_VIEW show one file each. A program
// forwards the hooks to DrawViewer, ViewerKey, ViewerMouse, EdCanClose, EdPaste, EdClosed
// and EdCommand, calls EdInit once and defines RunSaveAs to ask for a file name.
//
// A window can have more cursors (up to ED_MAXCUR+1): Ctrl+click (or Alt+click)
// adds or removes one, Ctrl+Alt+Up and Down add one on the line above or below, CM_ADDNEXT (Ctrl+D)
// selects the word and then adds its next occurrence, CM_CURSLINES puts one on each
// line of the selection, and typing on a block of columns types on each of its lines.
// The cursor keys, typing, Backspace, Delete, Enter, Tab and copy, cut and paste work
// at all of them; Esc or a plain click leaves one.
//
// Ins switches between inserting and overwriting (edOver, for all windows). The
// editor draws all its cursors itself, blinking (TvBlinkOn): an underline when
// inserting, a block (the cell in reverse) when overwriting. Where the screen cannot
// underline (tvUnder: the Linux console) the other cursors are blocks, the main one
// is the terminal's own (a block when overwriting, tvCurBig, where the terminal can
// change its shape), and the frame shows I or O after the position.
//
// All text lives in one pool of NUL-terminated lines, and every window owns a run of
// entries in the line tables. A line that outgrows its room moves to the end of the
// pool. The space it leaves is reclaimed when the pool fills up.
#ifndef TVEDIT_H
#define TVEDIT_H

#define W_VIEW 1

#define CM_NEW 150
#define CM_SAVE 151
#define CM_SAVEAS 152
#define CM_UNDO 153
#define CM_REDO 154
#define CM_CUT 155
#define CM_COPY 156
#define CM_PASTE 157
#define CM_SELALL 158
#define CM_FIND 159
#define CM_REPLACE 160
#define CM_FINDNEXT 161
#define CM_GOTO 162
#define CM_MATCH 163
#define CM_MARKSEL 164   // start or stop selecting with the plain cursor keys (as mc's F3)
#define CM_MARKBLK 165   // the same for a block of columns (Shift+F3)
#define CM_ADDNEXT 166   // select the word, then add a cursor at its next occurrence
#define CM_CURSLINES 167 // a cursor on each line of the selection or the block

// the input histories the editor's dialogs use (tv.h has 1..16; programs take the low ones)
#define ED_HIST_FIND 14
#define ED_HIST_REPL 15
#define ED_HIST_LINE 16

#define VW_POOL 4000000
#define VW_MAXLINES 100000
#define ED_MAXLINE 4000
#define ED_PATH 1024
#define ED_UNDOTEXT 1000000
#define ED_UNDORECS 20000
#define ED_CLIPMAX 1000000
int edTab=4;         // the columns between tab stops (Options)
int edInvis=0;       // tabs, spaces and line ends show as marks
int edOver=0;        // overwrite mode (Ins): typing replaces the character at the cursor

#define AT_SELECT A_ED_SELECT

typedef char* EdChars;
typedef int* EdInts;

char* vwText;
char* vwSpare;      // takes the text while compacting, and a file while it loads
int* vwLine;        // where each line starts in vwText
int* vwLen;         // its length in bytes
int* vwCap;         // the room it has, with the NUL
int* vwState;       // the highlighter state it starts in, -1 if not known yet
int vwTextN=0;
int edTextGen=0;     // one more at every change of any window's text (caches)
int vwLineN=0;

int RunSaveAs(int win);

// ---------------------------------------------------------------- syntax highlighting

// The languages, the window's field f: C/C++, Python, and anything else, where
// numbers, punctuation and the common comments (#, // and /* */) are coloured.
// LANG_NONE (no colours) is only for files with lines too long to colour.
#define LANG_NONE 0
#define LANG_C 1
#define LANG_PY 2
#define LANG_OTHER 3

#define HL_TEXT A_ED_TEXT
#define HL_KEYWORD A_ED_KEYWORD
#define HL_COMMENT A_ED_COMMENT
#define HL_STRING A_ED_STRING
#define HL_NUMBER A_ED_NUMBER
#define HL_PREPROC A_ED_PREPROC
#define HL_SYMBOL A_ED_SYMBOL

// The state a line starts in, carried over from the line before it.
#define HS_NORMAL 0
#define HS_COMMENT 1  // inside /* */
#define HS_STRING 2   // a string continued with a backslash
#define HS_PREPROC 3  // a directive continued with a backslash
#define HS_TRIPLE2 4  // inside a Python """ string
#define HS_TRIPLE1 5  // inside a Python ''' string

int hlRun=0;        // the state while a file is loading
int hlAt[4100];     // the colour of each byte of the line last scanned

char* hlWords;       // the C/C++ keywords
char* hlPyWords;     // the Python ones
int hlFirst[256];    // where the words with this first letter start, or -1: C/C++ at
                     // 0..127, Python at 128..255

// Fills hlFirst[base..base+127] for a word list grouped by first letter.
void HlIndex(char* words, int base)
{
	for(int i=0;i<128;i++)
		hlFirst[base+i]=-1;
	int i=0;
	int atStart=1;
	while(words[i]!=0)
	{
		int c=words[i];
		if(atStart)
			if(hlFirst[base+c]<0)hlFirst[base+c]=i;
		atStart=(c=='|');
		i++;
	}
}

void HlInit()
{
	// grouped by first letter, which is all the lookup needs
	hlWords="asm|auto|bool|break|case|catch|char|class|const|constexpr|const_cast|continue|"
		"decltype|default|delete|do|double|dynamic_cast|else|enum|explicit|extern|false|float|"
		"for|friend|goto|if|inline|int|long|mutable|namespace|new|noexcept|nullptr|operator|"
		"private|protected|public|register|reinterpret_cast|return|short|signed|sizeof|static|"
		"static_cast|struct|switch|template|this|throw|true|try|typedef|typename|union|unsigned|"
		"using|virtual|void|volatile|wchar_t|while|";
	hlPyWords="False|None|True|and|as|assert|async|await|break|class|cls|continue|def|del|"
		"elif|else|except|finally|for|from|global|if|import|in|is|lambda|nonlocal|not|or|"
		"pass|raise|return|self|try|while|with|yield|";
	HlIndex(hlWords,0);
	HlIndex(hlPyWords,128);
}

// Is the n bytes of text at vwText[p] a keyword of lang (LANG_C or LANG_PY)?
int HlIsKeyword(int lang, int p, int n)
{
	int first=(unsigned char)vwText[p];
	if(first>=128)return 0;
	char* words=hlWords;
	int w=hlFirst[first];
	if(lang==LANG_PY)
	{
		words=hlPyWords;
		w=hlFirst[128+first];
	}
	if(w<0)return 0;
	while(words[w]==first)
	{
		int k=0;
		while((k<n)&&(words[w+k]==vwText[p+k]))
			k++;
		if((k==n)&&(words[w+k]=='|'))
			return 1;
		while(words[w]!='|')
			w++;
		w++;
	}
	return 0;
}

int HlIdentStart(int c)
{
	if((c>='a')&&(c<='z'))return 1;
	if((c>='A')&&(c<='Z'))return 1;
	return c=='_';
}

int HlDigit(int c)
{
	return (c>='0')&&(c<='9');
}

// Colours a number starting at vwText[i] (0x1F, 1.5e-3, 1_000, suffixes) and
// returns where it ends.
int HlNumber(int start, int i)
{
	while(HlDigit(vwText[i])||HlIdentStart(vwText[i])||(vwText[i]=='.'))
	{
		int e=vwText[i];
		hlAt[i-start]=HL_NUMBER;
		i++;
		if((e=='e')||(e=='E'))
			if((vwText[i]=='-')||(vwText[i]=='+'))
			{
				hlAt[i-start]=HL_NUMBER;
				i++;
			}
	}
	return i;
}

// Colours the rest of the line from vwText[i] as a comment.
void HlToEnd(int start, int i)
{
	while(vwText[i]!=0)
	{
		hlAt[i-start]=HL_COMMENT;
		i++;
	}
}

// A byte that is not a letter, digit, space or UTF-8 is punctuation.
int HlPunct(int c)
{
	return (c>' ')&&(c<127);
}

// Colours the line starting at vwText[start] into hlAt and returns the state the
// next line starts in.
int HlLineC(int start, int state)
{
	int i=start;
	int pre=(state==HS_PREPROC);
	int blank=1;      // only spaces so far, so a # begins a directive
	int inString=(state==HS_STRING);
	int quote='"';
	int stringAt=HL_STRING;
	while(vwText[i]!=0)
	{
		int c=vwText[i];
		int n=vwText[i+1];
		if(state==HS_COMMENT)
		{
			hlAt[i-start]=HL_COMMENT;
			i++;
			if((c=='*')&&(n=='/'))
			{
				hlAt[i-start]=HL_COMMENT;
				i++;
				state=HS_NORMAL;
				if(pre)state=HS_PREPROC;
			}
		}
		else if(inString)
		{
			hlAt[i-start]=stringAt;
			i++;
			if((c==92)&&(n!=0))
			{
				hlAt[i-start]=stringAt;
				i++;
			}
			else if(c==quote)
			{
				inString=0;
				state=HS_NORMAL;
				if(pre)state=HS_PREPROC;
			}
		}
		else if((c=='/')&&(n=='/'))
		{
			while(vwText[i]!=0)
			{
				hlAt[i-start]=HL_COMMENT;
				i++;
			}
		}
		else if((c=='/')&&(n=='*'))
		{
			hlAt[i-start]=HL_COMMENT;
			hlAt[i+1-start]=HL_COMMENT;
			i=i+2;
			state=HS_COMMENT;
		}
		else if((c=='"')||(c==39))
		{
			quote=c;
			stringAt=HL_STRING;
			if(pre)stringAt=HL_PREPROC;
			inString=1;
			hlAt[i-start]=stringAt;
			i++;
		}
		else if(pre)
		{
			hlAt[i-start]=HL_PREPROC;
			i++;
		}
		else if((c=='#')&&blank)
		{
			pre=1;
			state=HS_PREPROC;
			hlAt[i-start]=HL_PREPROC;
			i++;
		}
		else if(HlDigit(c)||((c=='.')&&HlDigit(n)))i=HlNumber(start,i);
		else if(HlIdentStart(c))
		{
			int p=i;
			while(HlIdentStart(vwText[i])||HlDigit(vwText[i]))
				i++;
			int at=HL_TEXT;
			if(HlIsKeyword(LANG_C,p,i-p))at=HL_KEYWORD;
			for(int k=p;k<i;k++)
				hlAt[k-start]=at;
		}
		else
		{
			// spaces and UTF-8 bytes stay plain, the rest is punctuation
			hlAt[i-start]=HL_TEXT;
			if((c>' ')&&(c<127))hlAt[i-start]=HL_SYMBOL;
			i++;
		}
		if((c!=' ')&&(c!=9))blank=0;
	}
	if(state==HS_COMMENT)return HS_COMMENT;
	int continued=0;
	if(i>start)
		if(vwText[i-1]==92)continued=1;
	if(continued)
	{
		if(inString&&(quote=='"')&&!pre)return HS_STRING;
		if(pre)return HS_PREPROC;
	}
	return HS_NORMAL;
}

// Python: keywords, # comments, strings with their r/b/f/u prefixes, triple quoted
// strings across lines, @decorators, numbers and punctuation.
int HlLinePy(int start, int state)
{
	int i=start;
	int quote=0;        // the quote of the open string, 0 for none
	int triple=0;
	if(state==HS_TRIPLE2)
	{
		quote='"';
		triple=1;
	}
	if(state==HS_TRIPLE1)
	{
		quote=39;
		triple=1;
	}
	while(vwText[i]!=0)
	{
		int c=vwText[i];
		int n=vwText[i+1];
		if(quote!=0)
		{
			hlAt[i-start]=HL_STRING;
			i++;
			if((c==92)&&(n!=0))
			{
				hlAt[i-start]=HL_STRING;
				i++;
			}
			else if(c==quote)
			{
				if(!triple)quote=0;
				else if((vwText[i]==quote)&&(vwText[i+1]==quote))
				{
					hlAt[i-start]=HL_STRING;
					hlAt[i+1-start]=HL_STRING;
					i=i+2;
					quote=0;
				}
			}
		}
		else if(c=='#')
		{
			HlToEnd(start,i);
			while(vwText[i]!=0)i++;
		}
		else if((c=='"')||(c==39))
		{
			quote=c;
			triple=(n==c)&&(vwText[i+2]==c);
			int k=1;
			if(triple)k=3;
			for(int j=0;j<k;j++)
				hlAt[i+j-start]=HL_STRING;
			i=i+k;
		}
		else if(c=='@')
		{
			// a decorator: the @ and the dotted name after it
			hlAt[i-start]=HL_PREPROC;
			i++;
			while(HlIdentStart(vwText[i])||HlDigit(vwText[i])||(vwText[i]=='.'))
			{
				hlAt[i-start]=HL_PREPROC;
				i++;
			}
		}
		else if(HlDigit(c)||((c=='.')&&HlDigit(n)))i=HlNumber(start,i);
		else if(HlIdentStart(c))
		{
			int p=i;
			while(HlIdentStart(vwText[i])||HlDigit(vwText[i]))
				i++;
			int at=HL_TEXT;
			int q=vwText[i];
			if(((q=='"')||(q==39))&&(i-p<=2))
			{
				// a string prefix such as r, b, f, rb
				int all=1;
				for(int k=p;k<i;k++)
				{
					int l=LowerKey(vwText[k]);
					if((l!='r')&&(l!='b')&&(l!='f')&&(l!='u'))all=0;
				}
				if(all)at=HL_STRING;
			}
			if(at==HL_TEXT)
				if(HlIsKeyword(LANG_PY,p,i-p))at=HL_KEYWORD;
			for(int k=p;k<i;k++)
				hlAt[k-start]=at;
		}
		else
		{
			hlAt[i-start]=HL_TEXT;
			if(HlPunct(c))hlAt[i-start]=HL_SYMBOL;
			i++;
		}
	}
	if(triple&&(quote=='"'))return HS_TRIPLE2;
	if(triple&&(quote==39))return HS_TRIPLE1;
	return HS_NORMAL;
}

// Any other language: numbers and punctuation, and comments: // to the end of the
// line, /* */ across lines, and # to the end of the line where it starts the line
// or follows a space (so that #fff or a#b stay as they are).
int HlLineOther(int start, int state)
{
	int i=start;
	int prev=' ';
	while(vwText[i]!=0)
	{
		int c=vwText[i];
		int n=vwText[i+1];
		if(state==HS_COMMENT)
		{
			hlAt[i-start]=HL_COMMENT;
			i++;
			if((c=='*')&&(n=='/'))
			{
				hlAt[i-start]=HL_COMMENT;
				i++;
				state=HS_NORMAL;
			}
		}
		else if(((c=='/')&&(n=='/'))||((c=='#')&&((prev==' ')||(prev==9))))
		{
			HlToEnd(start,i);
			while(vwText[i]!=0)i++;
		}
		else if((c=='/')&&(n=='*'))
		{
			hlAt[i-start]=HL_COMMENT;
			hlAt[i+1-start]=HL_COMMENT;
			i=i+2;
			state=HS_COMMENT;
		}
		else if(HlDigit(c)||((c=='.')&&HlDigit(n)))i=HlNumber(start,i);
		else if(HlIdentStart(c))
		{
			// words stay plain, so that the digits in x86 or utf8 do too
			while(HlIdentStart(vwText[i])||HlDigit(vwText[i]))
			{
				hlAt[i-start]=HL_TEXT;
				i++;
			}
		}
		else
		{
			hlAt[i-start]=HL_TEXT;
			if(HlPunct(c))hlAt[i-start]=HL_SYMBOL;
			i++;
		}
		prev=vwText[i-1];
	}
	if(state==HS_COMMENT)return HS_COMMENT;
	return HS_NORMAL;
}

// Colours a line of lang into hlAt; returns the state the next line starts in.
int HlLine(int lang, int start, int state)
{
	if(lang==LANG_PY)return HlLinePy(start,state);
	if(lang==LANG_OTHER)return HlLineOther(start,state);
	return HlLineC(start,state);
}

// The extension of name, lower case, in ext (8 bytes), empty if none.
void HlExt(char* name, char* ext)
{
	int dot=-1;
	int k=0;
	while(name[k]!=0)
	{
		if(name[k]=='.')dot=k;
		k++;
	}
	int n=0;
	if(dot>=0)
	{
		k=dot+1;
		while((name[k]!=0)&&(n<7))
		{
			ext[n]=LowerKey(name[k]);
			n++;
			k++;
		}
	}
	ext[n]=0;
}

// Is ext one of the count names in the list known (separated by |)?
int HlExtIn(char* ext, char* known, int count)
{
	char item[8];
	for(int i=0;i<count;i++)
	{
		TvItemAt(known,i,&item[0],8);
		int same=1;
		int j=0;
		while((ext[j]!=0)||(item[j]!=0))
		{
			if(ext[j]!=item[j])same=0;
			if((ext[j]==0)||(item[j]==0))break;
			j++;
		}
		if(same)return 1;
	}
	return 0;
}

// The language of a file, from its name.
int HlLangOf(char* name)
{
	char ext[8];
	HlExt(name,&ext[0]);
	if(HlExtIn(&ext[0],"c|cc|cpp|cxx|h|hh|hpp|hxx|inl",9))return LANG_C;
	if(HlExtIn(&ext[0],"py|pyw|pyi",3))return LANG_PY;
	return LANG_OTHER;
}

// ---------------------------------------------------------------- the line pool

// Window fields: a top line, b left column, c first line in the tables, d line count,
// e the first wrapped row of line a shown, f the language (LANG_*) it is coloured as.

struct TEdit
{
	char path[ED_PATH];  // absolute, or empty for a new file
	int stamp;           // fs_stamp when last read or saved, -1 if not on disk
	int cx;              // the cursor, as a byte offset in line cy
	int cy;
	int want;            // the column up and down aim for, or -1
	int sel;             // set if the text between ax,ay and the cursor is selected
	int ax;
	int ay;
	int block;           // the selection is a block of columns, bac..bcc, lines ay..cy
	int bac;             // its columns: the anchor's and the cursor's, which may lie
	int bcc;             // past the end of their lines
	int mark;            // the cursor keys select as if Shift were held: 1, or 2 a block
	int ro;              // read-only
	int crlf;            // lines end in CR LF
	int ver;             // the id of the undo record the text is at
	int savedVer;
	int baseId;          // the id for "at the start of the undo log"
	int recN;            // undo records in use, with redo ones
	int recTop;          // those not undone
	int txtN;
	int skipGroup;       // a group too large to log
	int lastKind;        // what the last edit was, for grouping typing into one undo
};

TEdit ed[TV_MAXWIN];
EdInts edRec[TV_MAXWIN];
EdChars edTxt[TV_MAXWIN];
int edHasLog[TV_MAXWIN];  // the log is allocated on a window's first edit
char edErr[300];
int edId=1;
int edGroup=1;
int edTooBig=0;
int edEndX=0;       // where the last insert ended
int edEndY=0;
char edTail[4100];
char edIndent[4100];
char* edClip;
int edClipN=0;
int edClipBlock=0;   // what was last copied here is a block: its lines go in a column
int edClipSum=0;     // and its checksum, to tell if the desktop's clipboard still holds it
int edUntitled=0;
int edDrag=0;       // what a captured mouse is doing: 1 scroll thumb, 2 selecting
float edClickTime=0.;
int edClickX=-1;
int edClickY=-1;

void EdSetErr(char* s)
{
	StrCpy(&edErr[0],s,300);
}

int edErrHold=0;      // errors wait until all the cursors have had their turn
int edErrSeen=0;

void EdShowErr()
{
	if(edErrHold)
	{
		edErrSeen=1;
		return;
	}
	TvMessage("Editor",&edErr[0],0);
}

// ---------------------------------------------------------------- more cursors: data

// Besides its cursor in ed[win], a window may have up to ED_MAXCUR others, kept in
// edCur[win] in the order they come in the text, each with its own selection (never a
// block) and column for Up and Down. The text they are in moves them: EdRawInsert and
// EdRawDelete shift every one but the cursor being worked on (edCurAt).
#define ED_MAXCUR 500
#define CU_Y 0
#define CU_X 1
#define CU_AY 2
#define CU_AX 3
#define CU_SEL 4
#define CU_WANT 5
#define CU_SIZE 6
EdInts edCur[TV_MAXWIN];
int edCurN[TV_MAXWIN];    // the other cursors, 0 when there is one
int edCurHas[TV_MAXWIN];  // edCur[win] is allocated
int edCurAt=-1;           // while EdEach works: the slot whose cursor is in ed[win]
int edMultiG=-1;          // and the undo group all its edits go in, -2 until the first
int edPadGroup=-1;        // the group of the spaces EdBlockToCursors added, or -1

// A position after an insert at y,x that ends at ey,ex. One right at y,x goes after.
void EdCurShiftIns(int* c, int o, int y, int x, int ey, int ex)
{
	int py=c[o];
	int px=c[o+1];
	if((py==y)&&(px>=x))
	{
		c[o]=ey;
		c[o+1]=ex+px-x;
	}
	else if(py>y)c[o]=py+ey-y;
}

// A position after the text from y1,x1 to y2,x2 goes; one inside it goes to its start.
void EdCurShiftDel(int* c, int o, int y1, int x1, int y2, int x2)
{
	int py=c[o];
	int px=c[o+1];
	if((py<y1)||((py==y1)&&(px<=x1)))return;
	if((py<y2)||((py==y2)&&(px<x2)))
	{
		c[o]=y1;
		c[o+1]=x1;
	}
	else if(py==y2)
	{
		c[o]=y1;
		c[o+1]=x1+px-x2;
	}
	else c[o]=py-(y2-y1);
}

void EdCurInserted(int win, int y, int x, int ey, int ex)
{
	int n=edCurN[win];
	if(n==0)return;
	int* c=edCur[win];
	for(int s=0;s<n;s++)
		if(s!=edCurAt)
		{
			EdCurShiftIns(c,s*CU_SIZE+CU_Y,y,x,ey,ex);
			EdCurShiftIns(c,s*CU_SIZE+CU_AY,y,x,ey,ex);
		}
}

void EdCurDeleted(int win, int y1, int x1, int y2, int x2)
{
	int n=edCurN[win];
	if(n==0)return;
	int* c=edCur[win];
	for(int s=0;s<n;s++)
		if(s!=edCurAt)
		{
			EdCurShiftDel(c,s*CU_SIZE+CU_Y,y1,x1,y2,x2);
			EdCurShiftDel(c,s*CU_SIZE+CU_AY,y1,x1,y2,x2);
		}
}

void EdCurReady(int win)
{
	if(edCurHas[win])return;
	int* c=malloc((ED_MAXCUR+1)*CU_SIZE*4);
	edCur[win]=c;
	edCurHas[win]=1;
}

// The cursor in ed[win] to record o of c, and back.
void EdCurPut(int win, int* c, int o)
{
	TEdit& e=ed[win];
	c[o+CU_Y]=e.cy;
	c[o+CU_X]=e.cx;
	c[o+CU_AY]=e.ay;
	c[o+CU_AX]=e.ax;
	c[o+CU_SEL]=e.sel;
	c[o+CU_WANT]=e.want;
}

void EdCurGet(int win, int* c, int o)
{
	TEdit& e=ed[win];
	e.cy=c[o+CU_Y];
	e.cx=c[o+CU_X];
	e.ay=c[o+CU_AY];
	e.ax=c[o+CU_AX];
	e.sel=c[o+CU_SEL];
	e.want=c[o+CU_WANT];
	e.block=0;
}

void EdCurStore(int win, int s)
{
	EdCurPut(win,edCur[win],s*CU_SIZE);
}

void EdCurLoad(int win, int s)
{
	EdCurGet(win,edCur[win],s*CU_SIZE);
}

// Back to the one cursor of ed[win].
void EdCurClear(int win)
{
	edCurN[win]=0;
}

int EdPosCmp(int y1, int x1, int y2, int x2)
{
	if(y1!=y2)return y1-y2;
	return x1-x2;
}

// The text a cursor record covers, set by EdCurSpan: its start and end.
int cuY1=0;
int cuX1=0;
int cuY2=0;
int cuX2=0;

void EdCurSpan(int* c, int o)
{
	cuY1=c[o+CU_Y];
	cuX1=c[o+CU_X];
	cuY2=cuY1;
	cuX2=cuX1;
	if(!c[o+CU_SEL])return;
	int ay=c[o+CU_AY];
	int ax=c[o+CU_AX];
	if(EdPosCmp(ay,ax,cuY1,cuX1)<0)
	{
		cuY1=ay;
		cuX1=ax;
	}
	else
	{
		cuY2=ay;
		cuX2=ax;
	}
}

// Copies every line to the spare pool, leaving out the gaps.
void VwCompact()
{
	int n=0;
	for(int i=0;i<vwLineN;i++)
	{
		int size=vwLen[i]+1;
		memmove(&vwSpare[n],&vwText[vwLine[i]],size);
		vwLine[i]=n;
		vwCap[i]=size;
		n=n+size;
	}
	char* swap=vwText;
	vwText=vwSpare;
	vwSpare=swap;
	vwTextN=n;
}

// Makes sure this many bytes can be taken from the pool. Check first, since this moves text.
int VwRoom(int bytes)
{
	if(vwTextN+bytes<=VW_POOL)return 1;
	VwCompact();
	if(vwTextN+bytes<=VW_POOL)return 1;
	EdSetErr("The text pool is full.");
	return 0;
}

// Moves line i to the end of the pool with room for need bytes. VwRoom has made sure of
// those, so only a lone line being typed in may take more, for the keys still to come.
void VwGrow(int i, int need, int spare)
{
	if(vwCap[i]>=need)return;
	int size=need;
	if(spare)
	{
		size=need+need/2+16;
		if(vwTextN+size>VW_POOL)size=need;
	}
	int at=vwTextN;
	vwTextN=vwTextN+size;
	memmove(&vwText[at],&vwText[vwLine[i]],vwLen[i]+1);
	vwLine[i]=at;
	vwCap[i]=size;
}

// Opens k empty table entries at index at. Windows further on move along.
void VwOpenLines(int at, int k)
{
	int size=(vwLineN-at)*4;
	memmove(&vwLine[at+k],&vwLine[at],size);
	memmove(&vwLen[at+k],&vwLen[at],size);
	memmove(&vwCap[at+k],&vwCap[at],size);
	memmove(&vwState[at+k],&vwState[at],size);
	vwLineN=vwLineN+k;
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used)
			if((tvWin[i].type==W_VIEW)&&(tvWin[i].c>=at))
				tvWin[i].c=tvWin[i].c+k;
}

void VwCloseLines(int at, int k)
{
	int size=(vwLineN-at-k)*4;
	memmove(&vwLine[at],&vwLine[at+k],size);
	memmove(&vwLen[at],&vwLen[at+k],size);
	memmove(&vwCap[at],&vwCap[at+k],size);
	memmove(&vwState[at],&vwState[at+k],size);
	vwLineN=vwLineN-k;
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used)
			if((tvWin[i].type==W_VIEW)&&(tvWin[i].c>at))
				tvWin[i].c=tvWin[i].c-k;
}

// Adds a line at the end of the newest window. Returns 0 if it does not fit.
int VwAppend(TWin& t, char* s, int n)
{
	edTextGen++;
	if(vwLineN>=VW_MAXLINES)return 0;
	if(vwTextN+n+1>VW_POOL)return 0;
	int at=vwTextN;
	memmove(&vwText[at],s,n);
	vwText[at+n]=0;
	vwTextN=vwTextN+n+1;
	int i=vwLineN;
	vwLine[i]=at;
	vwLen[i]=n;
	vwCap[i]=n+1;
	vwState[i]=-1;
	vwLineN++;
	t.d++;
	return 1;
}

void VwAddLine(TWin& t, char* s)
{
	VwAppend(t,s,StrLen(s));
}

// Recomputes line states from line y on, until they agree with what follows.
void EdRehl(TWin& t, int y)
{
	if(!t.f)return;
	int state=vwState[t.c+y];
	if(state<0)state=HS_NORMAL;
	while(y<t.d)
	{
		vwState[t.c+y]=state;
		state=HlLine(t.f,vwLine[t.c+y],state);
		y++;
		if(y<t.d)
			if(vwState[t.c+y]==state)break;
	}
}

void EdRehlAll(TWin& t)
{
	int state=HS_NORMAL;
	for(int y=0;y<t.d;y++)
	{
		vwState[t.c+y]=state;
		if(t.f)state=HlLine(t.f,vwLine[t.c+y],state);
	}
}

// ---------------------------------------------------------------- edits without undo

// Inserts n bytes, which may hold line ends, at line y byte x. All or nothing.
int EdRawInsert(int win, int y, int x, char* s, int n)
{
	edTextGen++;
	TWin& t=tvWin[win];
	int i=t.c+y;
	int len=vwLen[i];
	int k=0;
	int seg=0;
	int firstSeg=-1;
	int tooLong=0;
	for(int o=0;o<n;o++)
	{
		int c=s[o];
		if(c==10)
		{
			if(firstSeg<0)firstSeg=seg;
			else if(seg>ED_MAXLINE)tooLong=1;
			k++;
			seg=0;
		}
		else seg++;
	}
	if(k==0)
	{
		if(len+n>ED_MAXLINE)tooLong=1;
	}
	else
	{
		if(x+firstSeg>ED_MAXLINE)tooLong=1;
		if(seg+len-x>ED_MAXLINE)tooLong=1;
	}
	if(tooLong)
	{
		snprintf(&edErr[0],300,"A line would be longer than the limit of %i bytes.",ED_MAXLINE);
		return 0;
	}
	if(vwLineN+k>VW_MAXLINES)
	{
		EdSetErr("There are too many lines.");
		return 0;
	}
	if(!VwRoom(len+n+k+16))return 0;
	if(k==0)
	{
		VwGrow(i,len+n+1,1);
		int p=vwLine[i];
		memmove(&vwText[p+x+n],&vwText[p+x],len-x+1);
		memmove(&vwText[p+x],s,n);
		vwLen[i]=len+n;
		edEndY=y;
		edEndX=x+n;
		EdRehl(t,y);
		EdCurInserted(win,y,x,edEndY,edEndX);
		return 1;
	}
	int tail=len-x;
	memmove(&edTail[0],&vwText[vwLine[i]+x],tail);
	VwGrow(i,x+firstSeg+1,0);
	int p=vwLine[i];
	memmove(&vwText[p+x],s,firstSeg);
	vwText[p+x+firstSeg]=0;
	vwLen[i]=x+firstSeg;
	VwOpenLines(i+1,k);
	t.d=t.d+k;
	int o=firstSeg+1;
	for(int j=1;j<=k;j++)
	{
		int e=o;
		while(e<n)
		{
			int c=s[e];
			if(c==10)break;
			e++;
		}
		int size=e-o;
		int total=size;
		if(j==k)total=size+tail;
		int at=vwTextN;
		vwTextN=vwTextN+total+1;
		memmove(&vwText[at],&s[o],size);
		if(j==k)memmove(&vwText[at+size],&edTail[0],tail);
		vwText[at+total]=0;
		vwLine[i+j]=at;
		vwLen[i+j]=total;
		vwCap[i+j]=total+1;
		vwState[i+j]=-1;
		if(j==k)
		{
			edEndY=y+k;
			edEndX=size;
		}
		o=e+1;
	}
	EdRehl(t,y);
	EdCurInserted(win,y,x,edEndY,edEndX);
	return 1;
}

// Can the text between these positions go? Joining lines may be too long.
int EdCanDelete(TWin& t, int y1, int x1, int y2, int x2)
{
	if(y1==y2)return 1;
	int total=x1+vwLen[t.c+y2]-x2;
	if(total>ED_MAXLINE)
	{
		snprintf(&edErr[0],300,"A line would be longer than the limit of %i bytes.",ED_MAXLINE);
		return 0;
	}
	return VwRoom(total+16);
}

// EdCanDelete comes first.
void EdRawDelete(int win, int y1, int x1, int y2, int x2)
{
	edTextGen++;
	TWin& t=tvWin[win];
	int i1=t.c+y1;
	int i2=t.c+y2;
	if(y1==y2)
	{
		int p=vwLine[i1];
		memmove(&vwText[p+x1],&vwText[p+x2],vwLen[i1]-x2+1);
		vwLen[i1]=vwLen[i1]-(x2-x1);
	}
	else
	{
		int tail=vwLen[i2]-x2;
		VwGrow(i1,x1+tail+1,0);
		memmove(&vwText[vwLine[i1]+x1],&vwText[vwLine[i2]+x2],tail+1);
		vwLen[i1]=x1+tail;
		VwCloseLines(i1+1,y2-y1);
		t.d=t.d-(y2-y1);
	}
	EdRehl(t,y1);
	EdCurDeleted(win,y1,x1,y2,x2);
}

// The bytes of the text between two positions, as EdGetText writes it.
int EdTextLen(TWin& t, int y1, int x1, int y2, int x2)
{
	if(y1==y2)return x2-x1;
	int n=vwLen[t.c+y1]-x1+1;
	for(int y=y1+1;y<y2;y++)
		n=n+vwLen[t.c+y]+1;
	return n+x2;
}

void EdGetText(TWin& t, int y1, int x1, int y2, int x2, char* out)
{
	int o=0;
	for(int y=y1;y<=y2;y++)
	{
		int from=0;
		if(y==y1)from=x1;
		int to=vwLen[t.c+y];
		if(y==y2)to=x2;
		memmove(&out[o],&vwText[vwLine[t.c+y]+from],to-from);
		o=o+to-from;
		if(y<y2)
		{
			out[o]=10;
			o++;
		}
	}
}

// ---------------------------------------------------------------- undo log

#define R_KIND 0
#define R_Y 1
#define R_X 2
#define R_LEN 3
#define R_OFF 4
#define R_GROUP 5
#define R_ID 6
#define R_SIZE 7

#define U_INSERT 1
#define U_DELETE 2

// Forgets the log. The text no longer matches any id, so it counts as modified.
void EdUndoClear(TEdit& e)
{
	e.recN=0;
	e.recTop=0;
	e.txtN=0;
	edId++;
	e.baseId=edId;
	e.ver=edId;
}

// Drops older groups so that the log has room. An undo must take back a whole group,
// so a group that does not fit goes unlogged and the log is cleared.
void EdUndoTrim(int win, int needText)
{
	TEdit& e=ed[win];
	int* rec=edRec[win];
	char* txt=edTxt[win];
	int cut=e.recN/2;
	if(cut<1)cut=1;
	// && would read past the records, so the bound is checked inside
	while(cut<e.recN)
	{
		if(e.txtN-rec[cut*R_SIZE+R_OFF]+needText<=ED_UNDOTEXT)break;
		cut++;
	}
	while(cut<e.recN)
	{
		if(rec[cut*R_SIZE+R_GROUP]!=rec[(cut-1)*R_SIZE+R_GROUP])break;
		cut++;
	}
	if(cut>=e.recN)
	{
		int group=edGroup;
		int partOfGroup=0;
		if(e.recN>0)
			if(rec[(e.recN-1)*R_SIZE+R_GROUP]==group)partOfGroup=1;
		EdUndoClear(e);
		if(partOfGroup)
		{
			e.skipGroup=group;
			edTooBig=1;
		}
		return;
	}
	int delta=rec[cut*R_SIZE+R_OFF];
	e.baseId=rec[(cut-1)*R_SIZE+R_ID];
	memmove(&txt[0],&txt[delta],e.txtN-delta);
	e.txtN=e.txtN-delta;
	memmove(&rec[0],&rec[cut*R_SIZE],(e.recN-cut)*R_SIZE*4);
	e.recN=e.recN-cut;
	for(int i=0;i<e.recN;i++)
		rec[i*R_SIZE+R_OFF]=rec[i*R_SIZE+R_OFF]-delta;
	e.recTop=e.recN;
}

void EdLog(int win, int kind, int y, int x, char* s, int n)
{
	TEdit& e=ed[win];
	// the edits at all the cursors undo together
	if(edMultiG==-2)edMultiG=edGroup;
	if(edMultiG>=0)edGroup=edMultiG;
	if(!edHasLog[win])
	{
		int* newRec=malloc(ED_UNDORECS*R_SIZE*4);
		char* newTxt=malloc(ED_UNDOTEXT);
		edRec[win]=newRec;
		edTxt[win]=newTxt;
		edHasLog[win]=1;
	}
	// anything that could be redone no longer can be
	e.recN=e.recTop;
	if(e.recN>0)
	{
		int* top=edRec[win];
		e.txtN=top[(e.recN-1)*R_SIZE+R_OFF]+top[(e.recN-1)*R_SIZE+R_LEN];
	}
	else e.txtN=0;
	if(n>ED_UNDOTEXT)
	{
		EdUndoClear(e);
		if(e.skipGroup!=edGroup)edTooBig=1;
		e.skipGroup=edGroup;
		return;
	}
	if(e.skipGroup==edGroup)
	{
		EdUndoClear(e);
		return;
	}
	while((e.recN>=ED_UNDORECS)||(e.txtN+n>ED_UNDOTEXT))
	{
		EdUndoTrim(win,n);
		if(e.skipGroup==edGroup)return;
	}
	int* rec=edRec[win];
	char* txt=edTxt[win];
	int r=e.recN*R_SIZE;
	memmove(&txt[e.txtN],s,n);
	edId++;
	rec[r+R_KIND]=kind;
	rec[r+R_Y]=y;
	rec[r+R_X]=x;
	rec[r+R_LEN]=n;
	rec[r+R_OFF]=e.txtN;
	rec[r+R_GROUP]=edGroup;
	rec[r+R_ID]=edId;
	e.txtN=e.txtN+n;
	e.recN++;
	e.recTop=e.recN;
	e.ver=edId;
}

int EdInsert(int win, int y, int x, char* s, int n)
{
	if(n==0)
	{
		edEndY=y;
		edEndX=x;
		return 1;
	}
	if(!EdRawInsert(win,y,x,s,n))return 0;
	int ey=edEndY;
	int ex=edEndX;
	EdLog(win,U_INSERT,y,x,s,n);
	edEndY=ey;
	edEndX=ex;
	return 1;
}

int EdDelete(int win, int y1, int x1, int y2, int x2)
{
	TWin& t=tvWin[win];
	if((y1==y2)&&(x1==x2))return 1;
	if(!EdCanDelete(t,y1,x1,y2,x2))return 0;
	int n=EdTextLen(t,y1,x1,y2,x2);
	// the spare pool is free between compactions, and too much for the log is not copied
	if(n<=ED_UNDOTEXT)EdGetText(t,y1,x1,y2,x2,vwSpare);
	EdLog(win,U_DELETE,y1,x1,vwSpare,n);
	EdRawDelete(win,y1,x1,y2,x2);
	return 1;
}

// Where inserting these n bytes at y,x ends.
void EdEndOf(char* s, int n, int y, int x)
{
	edEndY=y;
	edEndX=x;
	for(int o=0;o<n;o++)
	{
		int c=s[o];
		if(c==10)
		{
			edEndY++;
			edEndX=0;
		}
		else edEndX++;
	}
}

void EdSetCursor(int win, int y, int x)
{
	TEdit& e=ed[win];
	e.cy=y;
	e.cx=x;
	e.sel=0;
	e.block=0;
	e.mark=0;
	e.want=-1;
}

// Takes back the newest group of edits.
int EdUndo(int win)
{
	TEdit& e=ed[win];
	if(e.recTop==0)return 0;
	int* rec=edRec[win];
	char* txt=edTxt[win];
	int group=rec[(e.recTop-1)*R_SIZE+R_GROUP];
	while(e.recTop>0)
	{
		int r=(e.recTop-1)*R_SIZE;
		if(rec[r+R_GROUP]!=group)break;
		int y=rec[r+R_Y];
		int x=rec[r+R_X];
		int n=rec[r+R_LEN];
		int off=rec[r+R_OFF];
		if(rec[r+R_KIND]==U_INSERT)
		{
			EdEndOf(&txt[off],n,y,x);
			int ey=edEndY;
			int ex=edEndX;
			if(!EdCanDelete(tvWin[win],y,x,ey,ex))return 0;
			EdRawDelete(win,y,x,ey,ex);
			EdSetCursor(win,y,x);
		}
		else
		{
			if(!EdRawInsert(win,y,x,&txt[off],n))return 0;
			EdSetCursor(win,edEndY,edEndX);
		}
		e.recTop--;
	}
	if(e.recTop>0)e.ver=rec[(e.recTop-1)*R_SIZE+R_ID];
	else e.ver=e.baseId;
	e.lastKind=0;
	return 1;
}

int EdRedo(int win)
{
	TEdit& e=ed[win];
	if(e.recTop>=e.recN)return 0;
	int* rec=edRec[win];
	char* txt=edTxt[win];
	int group=rec[e.recTop*R_SIZE+R_GROUP];
	while(e.recTop<e.recN)
	{
		int r=e.recTop*R_SIZE;
		if(rec[r+R_GROUP]!=group)break;
		int y=rec[r+R_Y];
		int x=rec[r+R_X];
		int n=rec[r+R_LEN];
		int off=rec[r+R_OFF];
		if(rec[r+R_KIND]==U_INSERT)
		{
			if(!EdRawInsert(win,y,x,&txt[off],n))return 0;
			EdSetCursor(win,edEndY,edEndX);
		}
		else
		{
			EdEndOf(&txt[off],n,y,x);
			int ey=edEndY;
			int ex=edEndX;
			if(!EdCanDelete(tvWin[win],y,x,ey,ex))return 0;
			EdRawDelete(win,y,x,ey,ex);
			EdSetCursor(win,y,x);
		}
		e.ver=rec[r+R_ID];
		e.recTop++;
	}
	e.lastKind=0;
	return 1;
}

int EdModified(int win)
{
	return ed[win].ver!=ed[win].savedVer;
}

// ---------------------------------------------------------------- cursor

// The screen column of byte x in table line i.
int EdCol(int i, int x)
{
	int p=vwLine[i];
	int end=p+x;
	int col=0;
	while(p<end)
	{
		int c=TvUtf8(vwText,p);
		if(c==9)col=(col/edTab+1)*edTab;
		else col++;
	}
	return col;
}

// The byte in table line i at this screen column. Inside a tab it is the tab itself.
int EdByteAt(int i, int want)
{
	int start=vwLine[i];
	int p=start;
	int col=0;
	while(vwText[p]!=0)
	{
		int q=p;
		int c=TvUtf8(vwText,q);
		int next=col+1;
		if(c==9)next=(col/edTab+1)*edTab;
		if(next>want)break;
		col=next;
		p=q;
	}
	return p-start;
}

// ---------------------------------------------------------------- line numbers and wrapping

int edLineNums=0;    // line numbers on the left of all editor windows
int edWrap=0;        // long lines wrap at the window edge, breaking after a space
int edRowAt[4100];   // where each row of the line last wrapped starts, as byte offsets
int edRowCol[4100];  // and at which column of the line (EdCol of edRowAt)
int edRowN=1;

// The columns that the line numbers take.
int EdGutter(TWin& t)
{
	if(!edLineNums)return 0;
	int g=2;
	int n=t.d;
	while(n>=10)
	{
		n=n/10;
		g++;
	}
	if(g<4)g=4;
	return g;
}

int EdCols(TWin& t)
{
	int c=t.w-2-EdGutter(t);
	if(c<2)c=2;
	return c;
}

// Splits table line i into rows of cols columns (one row when not wrapping), in edRowAt.
void EdWrapLine(int i, int cols)
{
	edRowN=1;
	edRowAt[0]=0;
	edRowCol[0]=0;
	if(!edWrap)return;
	int start=vwLine[i];
	int p=start;
	int col=0;
	int rowCol=0;
	int brk=-1;
	int brkCol=0;
	while(vwText[p]!=0)
	{
		int q=p;
		int c=TvUtf8(vwText,q);
		int next=col+1;
		if(c==9)next=(col/edTab+1)*edTab;
		if((next-rowCol>cols)&&(edRowN<4096))
			if(p-start>edRowAt[edRowN-1])
			{
				int at=p-start;
				int atCol=col;
				if(brk>edRowAt[edRowN-1])
				{
					at=brk;
					atCol=brkCol;
				}
				edRowAt[edRowN]=at;
				edRowCol[edRowN]=atCol;
				edRowN++;
				rowCol=atCol;
				brk=-1;
			}
		if((c==' ')||(c==9))
		{
			brk=q-start;
			brkCol=next;
		}
		col=next;
		p=q;
	}
}

// The row of the last wrapped line that byte x is on.
int EdRowOf(int x)
{
	int r=0;
	while(r+1<edRowN)
	{
		if(edRowAt[r+1]>x)break;
		r++;
	}
	return r;
}

// The byte in row r of the last wrapped line, table line i, nearest to column want of the row.
int EdByteInRow(int i, int r, int want)
{
	int x=EdByteAt(i,edRowCol[r]+want);
	if(r+1<edRowN)
		if(x>=edRowAt[r+1])x=TvPrevChar(&vwText[vwLine[i]],edRowAt[r+1]);
	return x;
}

// Scrolls so that the cursor is in view.
void EdReveal(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int rows=t.h-2;
	int cols=EdCols(t);
	if(edWrap)
	{
		t.b=0;
		EdWrapLine(t.c+e.cy,cols);
		int cr=EdRowOf(e.cx);
		if(e.cy<t.a)
		{
			t.a=e.cy;
			t.e=cr;
			return;
		}
		if((e.cy==t.a)&&(cr<t.e))
		{
			t.e=cr;
			return;
		}
		// the screen row of the cursor
		int n=0;
		int y=t.a;
		int sub=t.e;
		while((y<e.cy)&&(n<rows))
		{
			EdWrapLine(t.c+y,cols);
			n=n+edRowN-sub;
			sub=0;
			y++;
		}
		if(y==e.cy)n=n+cr-sub;
		if(n<rows)return;
		// it goes on the last row: count rows back up from it
		int need=rows-1;
		y=e.cy;
		sub=cr;
		while(need>0)
		{
			if(sub>0)
			{
				sub--;
				need--;
			}
			else if(y>0)
			{
				y--;
				EdWrapLine(t.c+y,cols);
				sub=edRowN;
			}
			else break;
		}
		t.a=y;
		t.e=sub;
		return;
	}
	t.e=0;
	if(e.cy<t.a)t.a=e.cy;
	if(e.cy>=t.a+rows)t.a=e.cy-rows+1;
	int col=EdCol(t.c+e.cy,e.cx);
	if(col<t.b)t.b=col;
	if(col>=t.b+cols)t.b=col-cols+1;
}

// ---------------------------------------------------------------- matching brackets

int edBmY=-1;        // the bracket at the cursor, or -1
int edBmX=0;
int edBmY2=-1;       // and its partner, or -1 if it has none
int edBmX2=0;

int EdBracket(int c)
{
	if((c=='(')||(c=='[')||(c=='{'))return 1;
	if((c==')')||(c==']')||(c=='}'))return -1;
	return 0;
}

// What EdFindBrackets found last, for the same text, window and cursor: the search
// highlights up to 3000 lines and runs at every redraw, which an animation or a
// playing video makes many a second.
int edBkWin=-1, edBkGen=0, edBkC=0, edBkY=0, edBkX=0, edBkF=0, edBkD=0;
int edBkFound[4];

void EdFindBracketsNow(int win);

// Finds the bracket at or just before the cursor and its partner (edBm*).
void EdFindBrackets(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if((win!=edBkWin)||(edTextGen!=edBkGen)||(t.c!=edBkC)||(e.cy!=edBkY)||(e.cx!=edBkX)||(t.f!=edBkF)||(t.d!=edBkD))
	{
		EdFindBracketsNow(win);
		edBkWin=win;
		edBkGen=edTextGen;
		edBkC=t.c;
		edBkY=e.cy;
		edBkX=e.cx;
		edBkF=t.f;
		edBkD=t.d;
		edBkFound[0]=edBmY;
		edBkFound[1]=edBmX;
		edBkFound[2]=edBmY2;
		edBkFound[3]=edBmX2;
	}
	edBmY=edBkFound[0];
	edBmX=edBkFound[1];
	edBmY2=edBkFound[2];
	edBmX2=edBkFound[3];
}

// Finds the bracket at or just before the cursor and its partner, skipping
// brackets in comments and strings when the syntax is known.
void EdFindBracketsNow(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	edBmY=-1;
	edBmY2=-1;
	int i=t.c+e.cy;
	int start=vwLine[i];
	int x=-1;
	if(e.cx<vwLen[i])
		if(EdBracket(vwText[start+e.cx]))x=e.cx;
	if(x<0)
		if(e.cx>0)
			if(EdBracket(vwText[start+e.cx-1]))x=e.cx-1;
	if(x<0)return;
	if(t.f)
	{
		HlLine(t.f,start,vwState[i]);
		if((hlAt[x]==HL_COMMENT)||(hlAt[x]==HL_STRING))return;
	}
	int c=vwText[start+x];
	int dir=EdBracket(c);
	int other=')';
	if(c=='[')other=']';
	if(c=='{')other='}';
	if(c==')')other='(';
	if(c==']')other='[';
	if(c=='}')other='{';
	edBmY=e.cy;
	edBmX=x;
	int depth=0;
	int y=e.cy;
	int p=x+dir;
	for(int n=0;n<3000;n++)
	{
		int li=t.c+y;
		int ls=vwLine[li];
		if(n>0)
		{
			if(t.f)HlLine(t.f,ls,vwState[li]);
			if(dir>0)p=0;
			else p=vwLen[li]-1;
		}
		while((p>=0)&&(p<vwLen[li]))
		{
			int b=vwText[ls+p];
			int skip=0;
			if(t.f)skip=(hlAt[p]==HL_COMMENT)||(hlAt[p]==HL_STRING);
			if(!skip)
			{
				if(b==c)depth++;
				else if(b==other)
				{
					if(depth==0)
					{
						edBmY2=y;
						edBmX2=p;
						return;
					}
					depth--;
				}
			}
			p=p+dir;
		}
		y=y+dir;
		if((y<0)||(y>=t.d))return;
	}
}

// The selection in text order, in these.
int edY1=0;
int edX1=0;
int edY2=0;
int edX2=0;

void EdSelRange(TEdit& e)
{
	int forward=(e.ay<e.cy);
	if(e.ay==e.cy)forward=(e.ax<=e.cx);
	if(forward)
	{
		edY1=e.ay;
		edX1=e.ax;
		edY2=e.cy;
		edX2=e.cx;
	}
	else
	{
		edY1=e.cy;
		edX1=e.cx;
		edY2=e.ay;
		edX2=e.ax;
	}
}

// Moves the cursor, extending the selection or dropping it.
void EdMoveTo(int win, int y, int x, int extend)
{
	TEdit& e=ed[win];
	if(e.block)
	{
		// a block goes on as a plain selection from the same corner
		e.block=0;
		e.ax=EdByteAt(tvWin[win].c+e.ay,e.bac);
	}
	if(extend)
	{
		if(!e.sel)
		{
			e.sel=1;
			e.ay=e.cy;
			e.ax=e.cx;
		}
	}
	else e.sel=0;
	e.cy=y;
	e.cx=x;
	if(e.sel)
		if((e.ay==y)&&(e.ax==x))e.sel=0;
	e.lastKind=0;
	EdReveal(win);
}

int EdIsWord(int c)
{
	if(c>=0x80)return 1;
	return HlIdentStart(c)||HlDigit(c);
}

void EdWordLeft(int win, int extend)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(e.cx==0)
	{
		if(e.cy>0)EdMoveTo(win,e.cy-1,vwLen[t.c+e.cy-1],extend);
		return;
	}
	int p=vwLine[t.c+e.cy];
	int x=e.cx;
	while(x>0)
	{
		int c=(unsigned char)vwText[p+x-1];
		if(c>' ')break;
		x--;
	}
	if(x>0)
	{
		int c=(unsigned char)vwText[p+x-1];
		int word=EdIsWord(c);
		while(x>0)
		{
			int k=(unsigned char)vwText[p+x-1];
			if(EdIsWord(k)!=word)break;
			if(k<=' ')break;
			x--;
		}
	}
	EdMoveTo(win,e.cy,x,extend);
}

void EdWordRight(int win, int extend)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int i=t.c+e.cy;
	int len=vwLen[i];
	if(e.cx>=len)
	{
		if(e.cy<t.d-1)EdMoveTo(win,e.cy+1,0,extend);
		return;
	}
	int p=vwLine[i];
	int x=e.cx;
	int first=(unsigned char)vwText[p+x];
	if(first>' ')
	{
		int word=EdIsWord(first);
		while(x<len)
		{
			int k=(unsigned char)vwText[p+x];
			if(EdIsWord(k)!=word)break;
			if(k<=' ')break;
			x++;
		}
	}
	while(x<len)
	{
		int c=(unsigned char)vwText[p+x];
		if(c>' ')break;
		x++;
	}
	EdMoveTo(win,e.cy,x,extend);
}

// Selects the word at the cursor, for a double click.
void EdSelectWord(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int i=t.c+e.cy;
	int p=vwLine[i];
	int len=vwLen[i];
	int a=e.cx;
	int b=e.cx;
	while(a>0)
	{
		int c=(unsigned char)vwText[p+a-1];
		if(!EdIsWord(c))break;
		a--;
	}
	while(b<len)
	{
		int c=(unsigned char)vwText[p+b];
		if(!EdIsWord(c))break;
		b++;
	}
	if(a==b)return;
	e.ay=e.cy;
	e.ax=a;
	e.cx=b;
	e.sel=1;
	e.block=0;
	e.want=-1;
	EdReveal(win);
}

// ---------------------------------------------------------------- block selection

int edBY1=0;     // a block's lines and columns, set by EdBlockRange
int edBY2=0;
int edBC1=0;
int edBC2=0;

void EdBlockRange(TEdit& e)
{
	edBY1=e.ay;
	edBY2=e.cy;
	if(edBY1>edBY2)
	{
		edBY1=e.cy;
		edBY2=e.ay;
	}
	edBC1=e.bac;
	edBC2=e.bcc;
	if(edBC1>edBC2)
	{
		edBC1=e.bcc;
		edBC2=e.bac;
	}
}

// Alt+Shift with a cursor key: the cursor moves by screen columns, past line ends
// too, and the block from where it started to here is selected.
int EdBlockKey(int win, int key)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int rows=t.h-2;
	int col=EdCol(t.c+e.cy,e.cx);
	if(e.sel&&e.block)col=e.bcc;
	int y=e.cy;
	if(key==K_UP)y--;
	else if(key==K_DOWN)y++;
	else if(key==K_PGUP)y=y-rows;
	else if(key==K_PGDN)y=y+rows;
	else if(key==K_LEFT)col--;
	else if(key==K_RIGHT)col++;
	else if(key==K_HOME)col=0;
	else if(key==K_END)col=EdCol(t.c+e.cy,vwLen[t.c+e.cy]);
	else return 0;
	if(!(e.sel&&e.block))
	{
		e.ay=e.cy;
		e.bac=EdCol(t.c+e.cy,e.cx);
		e.ax=e.cx;
	}
	if(y<0)y=0;
	if(y>=t.d)y=t.d-1;
	if(col<0)col=0;
	e.sel=1;
	e.block=1;
	e.bcc=col;
	e.cy=y;
	e.cx=EdByteAt(t.c+y,col);
	e.want=col;
	e.lastKind=0;
	EdReveal(win);
	return 1;
}

// The bytes of line y within the block's columns, as edB1..edB2.
int edB1=0;
int edB2=0;

void EdBlockBytes(TWin& t, int y)
{
	edB1=EdByteAt(t.c+y,edBC1);
	edB2=EdByteAt(t.c+y,edBC2);   // a tab the block starts inside goes with it,
}                                 // one it ends inside stays

int EdSum(char* s, int n)
{
	int h=7;
	for(int i=0;i<n;i++)
		h=(h*31+(s[i]&255))&0xFFFFFF;
	return h+n*0x1000000;
}

// Copies the block, its lines joined by line ends. 0 if it is too large.
int EdBlockCopy(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdBlockRange(e);
	int n=0;
	for(int y=edBY1;y<=edBY2;y++)
	{
		EdBlockBytes(t,y);
		int len=edB2-edB1;
		if(n+len+1>ED_CLIPMAX)
		{
			TvMessage("Copy","The selection is too large for the clipboard.",0);
			return 0;
		}
		int p=vwLine[t.c+y];
		for(int k=0;k<len;k++)
			edClip[n+k]=vwText[p+edB1+k];
		n=n+len;
		if(y<edBY2)
		{
			edClip[n]=10;
			n++;
		}
	}
	edClipN=n;
	edClipBlock=1;
	edClipSum=EdSum(edClip,n);
	clip_set(edClip,n);
	return 1;
}

// Takes the block's columns out of its lines; the cursor goes to its top left.
int EdBlockDelete(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdBlockRange(e);
	for(int y=edBY1;y<=edBY2;y++)
	{
		EdBlockBytes(t,y);
		if(edB2>edB1)
			if(!EdDelete(win,y,edB1,y,edB2))return 0;
	}
	int x=EdByteAt(t.c+edBY1,edBC1);
	EdSetCursor(win,edBY1,x);
	return 1;
}

// Puts the lines of s (n bytes) one below the other at the cursor's column, with
// spaces after short lines and new lines at the end of the text as needed.
int EdBlockPaste(int win, char* s, int n)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int col=EdCol(t.c+e.cy,e.cx);
	int y0=e.cy;
	int y=y0;
	int i=0;
	char pad[4100];
	while(i<=n)
	{
		int j=i;
		while((j<n)&&(s[j]!=10))j++;
		if(y>=t.d)
		{
			int last=t.d-1;
			char nl[2];
			nl[0]=10;
			nl[1]=0;
			if(!EdInsert(win,last,vwLen[t.c+last],&nl[0],1))return 0;
		}
		int w=EdCol(t.c+y,vwLen[t.c+y]);
		int at=EdByteAt(t.c+y,col);
		if((w<col)&&(j>i))
		{
			int k=col-w;
			if(k>4000)k=4000;
			for(int q=0;q<k;q++)
				pad[q]=' ';
			if(!EdInsert(win,y,vwLen[t.c+y],&pad[0],k))return 0;
			at=vwLen[t.c+y];
		}
		if(j>i)
			if(!EdInsert(win,y,at,&s[i],j-i))return 0;
		y++;
		i=j+1;
	}
	EdSetCursor(win,y0,EdByteAt(t.c+y0,col));
	return 1;
}

// ---------------------------------------------------------------- edits with the cursor

void EdNewGroup(TEdit& e)
{
	edGroup++;
	e.lastKind=0;
}

// Runs of typing or of erasing undo as one step.
void EdKindGroup(TEdit& e, int kind)
{
	if(e.lastKind!=kind)edGroup++;
	e.lastKind=kind;
}

void EdAfterEdit(int win)
{
	if(edTooBig)
	{
		edTooBig=0;
		EdReveal(win);
		TvMessage("Editor","That change was too large to undo.",0);
	}
	EdReveal(win);
}

int EdDeleteSel(int win)
{
	TEdit& e=ed[win];
	if(!e.sel)return 1;
	if(e.block)return EdBlockDelete(win);
	EdSelRange(e);
	if(!EdDelete(win,edY1,edX1,edY2,edX2))return 0;
	EdSetCursor(win,edY1,edX1);
	return 1;
}

// Replaces the selection with this text, within the current undo group.
int EdPutText(int win, char* s, int n)
{
	TEdit& e=ed[win];
	int hadSel=e.sel;
	if(!EdDeleteSel(win))return 0;
	if(!EdInsert(win,e.cy,e.cx,s,n))
	{
		// (with more cursors an undo would take back their edits too)
		if(hadSel&&(edCurAt<0))EdUndo(win);
		return 0;
	}
	EdSetCursor(win,edEndY,edEndX);
	return 1;
}

void EdEraseBack(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(e.sel)
	{
		EdNewGroup(e);
		if(!EdDeleteSel(win))EdShowErr();
		return;
	}
	EdKindGroup(e,2);
	if(e.cx>0)
	{
		int i=t.c+e.cy;
		// counted from the line start, since UTF-8 may be damaged
		int p=vwLine[i];
		int q=p;
		int end=p+e.cx;
		int prev=p;
		while(q<end)
		{
			prev=q;
			TvUtf8(vwText,q);
		}
		int x=prev-p;
		EdDelete(win,e.cy,x,e.cy,e.cx);
		EdSetCursor(win,e.cy,x);
	}
	else if(e.cy>0)
	{
		int y=e.cy-1;
		int x=vwLen[t.c+y];
		if(EdDelete(win,y,x,e.cy,0))EdSetCursor(win,y,x);
		else EdShowErr();
	}
}

void EdEraseForward(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(e.sel)
	{
		EdNewGroup(e);
		if(!EdDeleteSel(win))EdShowErr();
		return;
	}
	EdKindGroup(e,3);
	int i=t.c+e.cy;
	if(e.cx<vwLen[i])
	{
		int q=vwLine[i]+e.cx;
		int from=q;
		TvUtf8(vwText,q);
		EdDelete(win,e.cy,e.cx,e.cy,e.cx+q-from);
	}
	else if(e.cy<t.d-1)
	{
		if(!EdDelete(win,e.cy,e.cx,e.cy+1,0))EdShowErr();
	}
	e.want=-1;
}

// A new line starts with the indentation of the one it came from.
void EdEnter(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdNewGroup(e);
	if(!EdDeleteSel(win))
	{
		EdShowErr();
		return;
	}
	int p=vwLine[t.c+e.cy];
	int n=0;
	edIndent[0]=10;
	while(n<e.cx)
	{
		int c=vwText[p+n];
		if((c!=' ')&&(c!=9))break;
		edIndent[n+1]=c;
		n++;
	}
	// one more level after an opening brace in C, or a colon in Python (comments
	// after it aside), with spaces if the line uses them or, in Python, always
	if((t.f==LANG_C)||(t.f==LANG_PY))
	{
		if(t.f==LANG_PY)HlLine(t.f,p,vwState[t.c+e.cy]);
		int b=e.cx-1;
		while(b>=0)
		{
			int c=vwText[p+b];
			int skip=(c==' ')||(c==9);
			if(t.f==LANG_PY)
				if(hlAt[b]==HL_COMMENT)skip=1;
			if(!skip)break;
			b--;
		}
		int opens=0;
		if(b>=0)
		{
			if((t.f==LANG_C)&&(vwText[p+b]=='{'))opens=1;
			if((t.f==LANG_PY)&&(vwText[p+b]==':')&&(hlAt[b]==HL_SYMBOL))opens=1;
		}
		if(opens)
		{
			if(((n>0)&&(edIndent[1]==' '))||((n==0)&&(t.f==LANG_PY)))
			{
				for(int k=0;k<edTab;k++)
					edIndent[n+1+k]=' ';
				n=n+edTab;
			}
			else
			{
				edIndent[n+1]=9;
				n++;
			}
		}
	}
	if(EdInsert(win,e.cy,e.cx,&edIndent[0],n+1))EdSetCursor(win,edEndY,edEndX);
	else EdShowErr();
	EdNewGroup(e);
}

void EdType(int win, char* s, int n, int isSpace)
{
	TEdit& e=ed[win];
	if(e.sel)EdNewGroup(e);
	else
	{
		EdKindGroup(e,1);
		// a word at a time
		if(isSpace)edGroup++;
	}
	// overwriting takes the character at the cursor first, in the same step to undo;
	// at the line's end it adds
	if(edOver&&!e.sel)
	{
		TWin& t=tvWin[win];
		int i=t.c+e.cy;
		if(e.cx<vwLen[i])
		{
			int q=vwLine[i]+e.cx;
			int from=q;
			TvUtf8(vwText,q);
			if(!EdDelete(win,e.cy,e.cx,e.cy,e.cx+q-from))EdShowErr();
		}
	}
	if(!EdPutText(win,s,n))EdShowErr();
	e.lastKind=1;
}

// The lines a Tab on a selection works on, in edY1..edY2.
void EdSelLines(TEdit& e)
{
	if(e.sel)
	{
		EdSelRange(e);
		if((edX2==0)&&(edY2>edY1))edY2--;
	}
	else
	{
		edY1=e.cy;
		edY2=e.cy;
	}
}

void EdIndentLines(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdSelLines(e);
	int y1=edY1;
	int y2=edY2;
	char tab[2];
	tab[0]=9;
	tab[1]=0;
	EdNewGroup(e);
	for(int y=y1;y<=y2;y++)
	{
		if(vwLen[t.c+y]>0)
		{
			if(!EdInsert(win,y,0,&tab[0],1))
			{
				EdShowErr();
				break;
			}
			if(y==e.cy)e.cx++;
			if(y==e.ay)e.ax++;
		}
	}
	EdNewGroup(e);
}

void EdUnindentLines(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdSelLines(e);
	int y1=edY1;
	int y2=edY2;
	EdNewGroup(e);
	for(int y=y1;y<=y2;y++)
	{
		int i=t.c+y;
		int p=vwLine[i];
		int n=0;
		int first=vwText[p];
		if(first==9)n=1;
		else
			while(n<edTab)
			{
				int c=vwText[p+n];
				if(c!=' ')break;
				n++;
			}
		if(n>0)
		{
			EdDelete(win,y,0,y,n);
			if(y==e.cy)
			{
				e.cx=e.cx-n;
				if(e.cx<0)e.cx=0;
			}
			if(y==e.ay)
			{
				e.ax=e.ax-n;
				if(e.ax<0)e.ax=0;
			}
		}
	}
	EdNewGroup(e);
}

void EdCopy(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(!e.sel)return;
	if(e.block)
	{
		EdBlockCopy(win);
		return;
	}
	EdSelRange(e);
	int n=EdTextLen(t,edY1,edX1,edY2,edX2);
	if(n>ED_CLIPMAX)
	{
		TvMessage("Copy","The selection is too large for the clipboard.",0);
		return;
	}
	EdGetText(t,edY1,edX1,edY2,edX2,edClip);
	edClipN=n;
	edClipBlock=0;
	// and to the desktop's clipboard, for other programs; edClip stays for when
	// there is none
	clip_set(edClip,n);
}

// Paste takes the desktop's clipboard when there is one, else what was copied here.
// 0 if the clipboard text is too large.
int EdClipFetch()
{
	int n=clip_get(edClip,ED_CLIPMAX);
	if(n==-2)
	{
		edClipN=0;
		TvMessage("Paste","The clipboard text is too large.",0);
		return 0;
	}
	if(n>=0)
	{
		edClipN=n;
		if(edClipBlock)
			if(EdSum(edClip,n)!=edClipSum)edClipBlock=0;
	}
	return 1;
}

// ---------------------------------------------------------------- opening and saving

// Where the part of the path after the last slash starts.
int EdBase(char* path)
{
	int base=0;
	int k=0;
	while(path[k]!=0)
	{
		if(path[k]=='/')base=k+1;
		k++;
	}
	return base;
}

// As fs_abspath, and -2 if the result would be cut short.
int EdAbsPath(char* path, char* out)
{
	int r=fs_abspath(path,out,ED_PATH);
	if(r>=0)
		if(StrLen(out)>=ED_PATH-1)return -2;
	return r;
}

void EdResetWindow(int win)
{
	TEdit& e=ed[win];
	e.path[0]=0;
	e.stamp=-1;
	e.cx=0;
	e.cy=0;
	e.want=-1;
	e.sel=0;
	e.block=0;
	e.mark=0;
	e.bac=0;
	e.bcc=0;
	e.ax=0;
	e.ay=0;
	e.ro=0;
	e.crlf=0;
	e.skipGroup=-1;
	e.lastKind=0;
	edCurN[win]=0;
	EdUndoClear(e);
	e.savedVer=e.ver;
}

int NewViewer(char* title)
{
	int win=TvNew(W_VIEW,title,0,1,10,10,WF_RESIZE);
	if(win<0)return -1;
	TWin& t=tvWin[win];
	int n=tvNZ-1;
	t.x=n*2;
	t.y=1+n;
	t.w=tvW*3/4;
	t.h=tvH-4;
	if(t.w<30)t.w=30;
	t.c=vwLineN;
	t.d=0;
	EdResetWindow(win);
	edHasLog[win]=0;
	return win;
}

// Gives a closed window's lines back. Its text stays until the next compaction.
void EdClosed(int win)
{
	TWin& t=tvWin[win];
	if(t.d>0)VwCloseLines(t.c,t.d);
	t.d=0;
	if(edHasLog[win])
	{
		int* oldRec=edRec[win];
		char* oldTxt=edTxt[win];
		free(oldRec);
		free(oldTxt);
		edHasLog[win]=0;
	}
}

// A new empty window, with a file name if it is to create that file.
int EdNewFile(char* path)
{
	char title[48];
	if(path[0]==0)
	{
		edUntitled++;
		snprintf(&title[0],48,"Untitled %i",edUntitled);
	}
	else StrCpy(&title[0],&path[EdBase(path)],48);
	int win=NewViewer(&title[0]);
	if(win<0)
	{
		TvMessage("Error","Too many windows are open.",0);
		return -1;
	}
	if(!VwAppend(tvWin[win],"",0))
	{
		TvClose(win);
		TvMessage("Error","The text pool is full.",0);
		return -1;
	}
	StrCpy(&ed[win].path[0],path,ED_PATH);
	tvWin[win].f=HlLangOf(path);
	EdRehlAll(tvWin[win]);
	return win;
}

// The window showing this file, or -1.
int EdFindPath(char* path)
{
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used)
			if(tvWin[i].type==W_VIEW)
			{
				char* other=&ed[i].path[0];
				int k=0;
				int same=(other[0]!=0);
				while(same)
				{
					int a=other[k];
					int b=path[k];
					if(a!=b)same=0;
					if((a==0)||(b==0))break;
					k++;
				}
				if(same)return i;
			}
	return -1;
}

// Reads a file into a new window, as read-only if saving it could lose anything.
int OpenFile(char* name)
{
	char full[ED_PATH];
	int where=EdAbsPath(name,&full[0]);
	if(where==-2)
	{
		TvMessage("Error","The path of this file is too long.",0);
		return -1;
	}
	if(where<0)
	{
		TvMessage("Error","There is no such directory.",0);
		return -1;
	}
	int open=EdFindPath(&full[0]);
	if(open>=0)
	{
		TvToFront(open);
		return open;
	}
	if(where==0)return EdNewFile(&full[0]);
	int size=fs_size(&full[0]);
	if(size<0)
	{
		fs_error(&edErr[0],300);
		EdShowErr();
		return -1;
	}
	if(vwTextN+size+1024>VW_POOL)VwCompact();
	int n=fs_load(&full[0],vwSpare,VW_POOL-1);
	if(n<0)
	{
		fs_error(&edErr[0],300);
		EdShowErr();
		return -1;
	}
	int win=NewViewer(&full[EdBase(&full[0])]);
	if(win<0)
	{
		TvMessage("Error","Too many windows are open.",0);
		return -1;
	}
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	StrCpy(&e.path[0],&full[0],ED_PATH);
	e.stamp=fs_stamp(&full[0]);
	int truncated=(n<size);
	int nuls=0;
	int longLines=0;
	int crlfs=0;
	int lfs=0;
	int start=0;
	int i=0;
	while(i<=n)
	{
		int c=0;
		int atEnd=(i==n);
		if(!atEnd)c=vwSpare[i];
		if(atEnd||(c==10))
		{
			int len=i-start;
			if(!atEnd)
			{
				int cr=0;
				if(len>0)
					if(vwSpare[i-1]==13)cr=1;
				if(cr)
				{
					len--;
					crlfs++;
				}
				else lfs++;
			}
			if(len>ED_MAXLINE)longLines=1;
			if(!VwAppend(t,&vwSpare[start],len))
			{
				truncated=1;
				break;
			}
			start=i+1;
		}
		else if(c==0)
		{
			nuls=1;
			vwSpare[i]='.';
		}
		i++;
	}
	if(t.d==0)
		VwAppend(t,"",0);
	e.crlf=(crlfs>lfs);
	e.ro=truncated|nuls|longLines;
	t.f=LANG_NONE;
	if(!longLines)t.f=HlLangOf(&full[0]);
	EdRehlAll(t);
	if(truncated)
		TvMessage("Read only","The file is too large, so only its beginning is shown.\nIt cannot be edited.",0);
	else if(nuls)
		TvMessage("Read only","This looks like a binary file, with NUL bytes shown as dots.\nIt cannot be edited.",0);
	else if(longLines)
	{
		snprintf(&edErr[0],300,"This file has lines longer than %i bytes.\nIt cannot be edited.",ED_MAXLINE);
		TvMessage("Read only",&edErr[0],0);
	}
	else if((crlfs>0)&&(lfs>0))
	{
		if(e.crlf)TvMessage("Line ends","This file mixes CR LF and LF line ends.\nSaving it will use CR LF for all of them.",0);
		else TvMessage("Line ends","This file mixes CR LF and LF line ends.\nSaving it will use LF for all of them.",0);
	}
	return win;
}

// Writes the window's text to path. Returns 1 on success.
int EdWriteTo(int win, char* path)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(!fs_save_begin(path))
	{
		fs_error(&edErr[0],300);
		EdShowErr();
		return 0;
	}
	char nl[3];
	int nlN=1;
	nl[0]=10;
	if(e.crlf)
	{
		nl[0]=13;
		nl[1]=10;
		nlN=2;
	}
	nl[nlN]=0;
	int ok=1;
	for(int y=0;y<t.d;y++)
	{
		int i=t.c+y;
		if(!fs_save_write(&vwText[vwLine[i]],vwLen[i]))ok=0;
		if(ok)
			if(y<t.d-1)
				if(!fs_save_write(&nl[0],nlN))ok=0;
		if(!ok)break;
	}
	if(!fs_save_end(ok))ok=0;
	if(!ok)
	{
		fs_error(&edErr[0],300);
		EdShowErr();
		return 0;
	}
	return 1;
}

// Saves under this absolute path and makes it the window's file.
int EdSaveAs(int win, char* path)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(!EdWriteTo(win,path))return 0;
	char copy[ED_PATH];
	StrCpy(&copy[0],path,ED_PATH);
	StrCpy(&e.path[0],&copy[0],ED_PATH);
	StrCpy(&t.title[0],&copy[EdBase(&copy[0])],48);
	e.stamp=fs_stamp(&copy[0]);
	e.savedVer=e.ver;
	int c=HlLangOf(&copy[0]);
	if(c!=t.f)
	{
		t.f=c;
		EdRehlAll(t);
	}
	return 1;
}

int EdSave(int win)
{
	TEdit& e=ed[win];
	if(e.ro)
	{
		TvMessage("Save","This window is read-only.",0);
		return 0;
	}
	if(e.path[0]==0)return RunSaveAs(win);
	if(e.stamp>=0)
	{
		int now=fs_stamp(&e.path[0]);
		if((now>=0)&&(now!=e.stamp))
			if(TvMessage("Save","The file has changed on disk since it was read.\nOverwrite those changes?",1)!=CM_YES)
				return 0;
	}
	return EdSaveAs(win,&e.path[0]);
}

// Asks about unsaved changes. Returns 0 if the window should stay.
int EdCanClose(int win)
{
	if(tvWin[win].type!=W_VIEW)return 1;
	if(!EdModified(win))return 1;
	TvToFront(win);
	char msg[100];
	snprintf(&msg[0],100,"Save the changes to %s?",&tvWin[win].title[0]);
	int r=TvChoose("Unsaved changes",&msg[0],"~S~ave|~D~iscard|~C~ancel");
	if(r==0)return EdSave(win);
	return r==1;
}

// Asks about every window with unsaved changes. Returns 0 to keep running, 1 to quit
// and 2 if nothing was unsaved, so that the caller may still want to ask.
int EdCanQuit()
{
	int asked=0;
	for(int i=0;i<TV_MAXWIN;i++)
		if(tvWin[i].used)
			if((tvWin[i].type==W_VIEW)&&EdModified(i))
			{
				asked=1;
				if(!EdCanClose(i))return 0;
			}
	if(asked)return 1;
	return 2;
}

// ---------------------------------------------------------------- search

char edFind[200];
char edRepl[200];
int edCase=0;
int edWhole=0;
int edFoundY=0;
int edFoundX=0;

int EdMatch(int p, int x, int n, int len)
{
	for(int k=0;k<n;k++)
	{
		int a=vwText[p+x+k];
		int b=edFind[k];
		if(!edCase)
		{
			a=LowerKey(a);
			b=LowerKey(b);
		}
		if(a!=b)return 0;
	}
	if(edWhole)
	{
		if(x>0)
		{
			int c=(unsigned char)vwText[p+x-1];
			if(EdIsWord(c))return 0;
		}
		if(x+n<len)
		{
			int c=(unsigned char)vwText[p+x+n];
			if(EdIsWord(c))return 0;
		}
	}
	return 1;
}

// The first match at or after y,x, in edFoundY,edFoundX. Returns 0 if there is none.
int EdSearch(TWin& t, int y, int x)
{
	int n=StrLen(&edFind[0]);
	if(n==0)return 0;
	while(y<t.d)
	{
		int i=t.c+y;
		int p=vwLine[i];
		int len=vwLen[i];
		while(x+n<=len)
		{
			if(EdMatch(p,x,n,len))
			{
				edFoundY=y;
				edFoundX=x;
				return 1;
			}
			x++;
		}
		y++;
		x=0;
	}
	return 0;
}

void EdSelectFound(int win)
{
	TEdit& e=ed[win];
	e.ay=edFoundY;
	e.ax=edFoundX;
	e.cy=edFoundY;
	e.cx=edFoundX+StrLen(&edFind[0]);
	e.sel=1;
	e.block=0;
	e.want=-1;
	e.lastKind=0;
	EdReveal(win);
}

void EdFindNext(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int found=EdSearch(t,e.cy,e.cx);
	if(!found)found=EdSearch(t,0,0);
	if(found)EdSelectFound(win);
	else
	{
		snprintf(&edErr[0],300,"Not found: %s",&edFind[0]);
		TvMessage("Find",&edErr[0],0);
	}
}

// The selection, if on one line, is the likely thing to search for.
void EdFindFromSel(int win)
{
	TEdit& e=ed[win];
	if(!e.sel)return;
	if(e.ay!=e.cy)return;
	EdSelRange(e);
	int n=edX2-edX1;
	if(n>190)return;
	memmove(&edFind[0],&vwText[vwLine[tvWin[win].c+e.cy]+edX1],n);
	edFind[n]=0;
}

void EdReplaceAll(int win)
{
	TEdit& e=ed[win];
	TWin& t=tvWin[win];
	int n=StrLen(&edFind[0]);
	int rn=StrLen(&edRepl[0]);
	int count=0;
	int y=0;
	int x=0;
	EdNewGroup(e);
	while(EdSearch(t,y,x))
	{
		y=edFoundY;
		x=edFoundX;
		if(!EdDelete(win,y,x,y,x+n))break;
		if(!EdInsert(win,y,x,&edRepl[0],rn))
		{
			EdShowErr();
			break;
		}
		x=x+rn;
		count++;
	}
	EdNewGroup(e);
	if(count>0)EdSetCursor(win,y,x);
	EdAfterEdit(win);
	snprintf(&edErr[0],300,"%i replaced.",count);
	TvMessage("Replace",&edErr[0],0);
}

// Asks about each match from the cursor on.
void EdReplaceAsking(int win)
{
	TEdit& e=ed[win];
	TWin& t=tvWin[win];
	int rn=StrLen(&edRepl[0]);
	int count=0;
	int y=e.cy;
	int x=e.cx;
	if(e.sel)
	{
		EdSelRange(e);
		y=edY1;
		x=edX1;
	}
	EdNewGroup(e);
	int all=0;
	while(EdSearch(t,y,x))
	{
		y=edFoundY;
		x=edFoundX;
		int answer=0;
		if(!all)
		{
			EdSelectFound(win);
			int row=t.y+1+e.cy-t.a;
			int at=row+2;
			if(row>=tvH/2)at=row-8;
			if(at<1)at=1;
			answer=TvChooseAt("Replace","Replace this one?","~Y~es|~N~o|~A~ll|~C~ancel",at);
		}
		if(answer==2)
		{
			all=1;
			answer=0;
		}
		if((answer<0)||(answer==3))break;
		if(answer==1)
			x=x+StrLen(&edFind[0]);
		else
		{
			if(!EdDelete(win,y,x,y,x+StrLen(&edFind[0])))break;
			if(!EdInsert(win,y,x,&edRepl[0],rn))
			{
				EdShowErr();
				break;
			}
			x=x+rn;
			count++;
		}
		EdSetCursor(win,y,x);
	}
	EdNewGroup(e);
	EdAfterEdit(win);
	snprintf(&edErr[0],300,"%i replaced.",count);
	TvMessage("Replace",&edErr[0],0);
}

void RunFind(int win, int replacing)
{
	TEdit& e=ed[win];
	EdFindFromSel(win);
	int h=11;
	if(replacing)h=13;
	char* title="Find";
	if(replacing)title="Replace";
	int dlg=TvNewCentered(0,title,56,h,WF_DIALOG);
	if(dlg<0)return;
	TvAdd(dlg,C_LABEL,3,2,10,1,"~F~ind:",0);
	int inFind=TvAdd(dlg,C_INPUT,14,2,38,1,&edFind[0],0);
	tvCtl[inFind].val=StrLen(&edFind[0]);
	TvInputHistory(inFind,ED_HIST_FIND);
	int inRepl=-1;
	int row=4;
	if(replacing)
	{
		TvAdd(dlg,C_LABEL,3,4,10,1,"~W~ith:",0);
		inRepl=TvAdd(dlg,C_INPUT,14,4,38,1,&edRepl[0],0);
		tvCtl[inRepl].val=StrLen(&edRepl[0]);
		TvInputHistory(inRepl,ED_HIST_REPL);
		row=6;
	}
	int boxCase=TvAdd(dlg,C_CHECK,3,row,24,1,"Match ~c~ase",0);
	int boxWhole=TvAdd(dlg,C_CHECK,3,row+1,24,1,"Whole w~o~rds",0);
	tvCtl[boxCase].val=edCase;
	tvCtl[boxWhole].val=edWhole;
	int by=row+3;
	if(replacing)
	{
		int b=TvAdd(dlg,C_BUTTON,4,by,14,2,"~R~eplace",CM_OK);
		tvCtl[b].isDefault=1;
		TvAdd(dlg,C_BUTTON,21,by,14,2,"Replace ~a~ll",CM_YES);
		TvAdd(dlg,C_BUTTON,38,by,14,2,"Cancel",CM_CANCEL);
	}
	else
	{
		int b=TvAdd(dlg,C_BUTTON,12,by,14,2,"~N~ext",CM_OK);
		tvCtl[b].isDefault=1;
		TvAdd(dlg,C_BUTTON,30,by,14,2,"Cancel",CM_CANCEL);
	}
	tvWin[dlg].focus=inFind;
	int res=TvExec(dlg);
	if(res!=CM_CANCEL)
	{
		StrCpy(&edFind[0],&tvCtl[inFind].text[0],200);
		if(replacing)StrCpy(&edRepl[0],&tvCtl[inRepl].text[0],200);
		// Replace all ends with CM_YES, which does not keep the history itself
		if(res==CM_YES)
		{
			TvHistAdd(ED_HIST_FIND,&edFind[0]);
			TvHistAdd(ED_HIST_REPL,&edRepl[0]);
		}
		edCase=tvCtl[boxCase].val;
		edWhole=tvCtl[boxWhole].val;
	}
	TvClose(dlg);
	if(res==CM_CANCEL)return;
	if(edFind[0]==0)return;
	if(!replacing)
	{
		// from the start of a selection, so the text just searched for is found again
		if(e.sel)
		{
			EdSelRange(e);
			EdSetCursor(win,edY1,edX1);
		}
		EdFindNext(win);
	}
	else if(res==CM_YES)EdReplaceAll(win);
	else EdReplaceAsking(win);
}

void RunGoto(int win)
{
	TWin& t=tvWin[win];
	int dlg=TvNewCentered(0,"Go to line",36,9,WF_DIALOG);
	if(dlg<0)return;
	TvAdd(dlg,C_LABEL,3,2,10,1,"~L~ine:",0);
	int in=TvAdd(dlg,C_INPUT,11,2,20,1,"",0);
	TvInputHistory(in,ED_HIST_LINE);
	int b=TvAdd(dlg,C_BUTTON,5,5,12,2,"O~K~",CM_OK);
	tvCtl[b].isDefault=1;
	TvAdd(dlg,C_BUTTON,19,5,12,2,"Cancel",CM_CANCEL);
	tvWin[dlg].focus=in;
	int res=TvExec(dlg);
	int line=0;
	int digits=0;
	int k=0;
	while(tvCtl[in].text[k]!=0)
	{
		int c=tvCtl[in].text[k];
		if((c>='0')&&(c<='9')&&(line<100000000))
		{
			line=line*10+c-'0';
			digits=1;
		}
		k++;
	}
	TvClose(dlg);
	if((res!=CM_OK)||!digits)return;
	if(line<1)line=1;
	if(line>t.d)line=t.d;
	EdSetCursor(win,line-1,0);
	ed[win].lastKind=0;
	EdReveal(win);
}

// ---------------------------------------------------------------- the window

void EdPutCell(int x, int y, int c, int at)
{
	if(c<32)c=0x2400+c;
	else if(c==127)c=0x2421;
	else if((c>=0x80)&&(c<0xA0))c='?';
	TvPut(x,y,c,at);
}

// The selection, when it is part of one line, and where it occurs again in the line
// being drawn: those places are marked in edSameAt.
char edSame[256];
int edSameN=0;
int edSameAt[4100];

void EdSameText(TWin& t, TEdit& e)
{
	edSameN=0;
	if(!e.sel||e.block)return;
	if(edY1!=edY2)return;
	int n=edX2-edX1;
	if((n<=0)||(n>255))return;
	int p=vwLine[t.c+edY1]+edX1;
	int blank=1;
	for(int k=0;k<n;k++)
	{
		int c=vwText[p+k];
		edSame[k]=c;
		if((c!=' ')&&(c!=9))blank=0;
	}
	if(blank)return;
	edSameN=n;
}

// Marks in edSameAt the bytes of line i inside an occurrence of edSame.
int EdSameLine(int i)
{
	if(edSameN==0)return 0;
	int len=vwLen[i];
	if(len>4096)len=4096;
	int p=vwLine[i];
	int any=0;
	for(int k=0;k<len;k++)
		edSameAt[k]=0;
	int x=0;
	while(x+edSameN<=len)
	{
		int ok=1;
		for(int k=0;k<edSameN;k++)
			if(vwText[p+x+k]!=edSame[k])
			{
				ok=0;
				break;
			}
		if(ok)
		{
			for(int k=0;k<edSameN;k++)
				edSameAt[x+k]=1;
			any=1;
			x=x+edSameN;
		}
		else x++;
	}
	return any;
}

// The other cursors on line k (len bytes) in edCurMk: 1 a selected byte (len: the
// line end), 2 a cursor there. 0 if there are none.
int edCurMk[4100];

int EdCurMarks(int win, int k, int len)
{
	int n=edCurN[win];
	int* c=edCur[win];
	int lim=len+1;
	if(lim>4096)lim=4096;
	int any=0;
	for(int s=0;s<n;s++)
	{
		int o=s*CU_SIZE;
		EdCurSpan(c,o);
		if(cuY1>k)break;
		if(cuY2<k)continue;
		if(!any)
		{
			for(int q=0;q<lim;q++)
				edCurMk[q]=0;
			any=1;
		}
		if(c[o+CU_SEL])
		{
			int a=0;
			int b=len+1;
			if(k==cuY1)a=cuX1;
			if(k==cuY2)b=cuX2;
			if(b>lim)b=lim;
			for(int q=a;q<b;q++)
				edCurMk[q]=edCurMk[q]|1;
		}
		if((c[o+CU_Y]==k)&&(c[o+CU_X]<lim))edCurMk[c[o+CU_X]]=edCurMk[c[o+CU_X]]|2;
	}
	return any;
}

// A cell with a cursor on it: underlined when inserting (where the screen can
// underline), else in its colours the other way round, a block.
int EdCaretAt(int at, int big)
{
	if(tvUnder&&!big)return at|TV_UNDER;
	return TV_RGB|(TvTo15(TvAtBg(at))<<15)|TvTo15(TvAtFg(at));
}

void DrawViewer(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	tvWinDirty[win]=EdModified(win);   // for the window list
	int rows=t.h-2;
	int cols=EdCols(t);
	int g=EdGutter(t);
	int x0=t.x+1+g;
	int front=(TvTop()==win);
	if(e.sel)EdSelRange(e);
	int blk=e.sel&&e.block;
	if(blk)EdBlockRange(e);
	EdSameText(t,e);
	edBmY=-1;
	edBmY2=-1;
	if(front)EdFindBrackets(win);
	int curRow=-1;
	int curCol=0;
	int j=0;
	int k=t.a;
	// the editor's own background, under the text and past its end
	TvFill(t.x+1,t.y+1,t.w-2,rows,' ',A_ED_TEXT);
	if(g>0)TvFill(t.x+1,t.y+1,g,rows,' ',A_ED_LINENO);
	int sub=0;
	if(edWrap)sub=t.e;
	while((j<rows)&&(k<t.d))
	{
		int i=t.c+k;
		int start=vwLine[i];
		int selA=-1;
		int selB=-1;
		int inBlk=blk&&(k>=edBY1)&&(k<=edBY2);
		int same=EdSameLine(i);
		int mk=0;
		if(edCurN[win]>0)mk=EdCurMarks(win,k,vwLen[i]);
		int blinkOn=1;
		if(mk)blinkOn=TvBlinkOn();
		if(e.sel&&!blk)
			if((k>=edY1)&&(k<=edY2))
			{
				selA=0;
				selB=vwLen[i]+1;
				if(k==edY1)selA=edX1;
				if(k==edY2)selB=edX2;
			}
		if(t.f)HlLine(t.f,start,vwState[i]);
		EdWrapLine(i,cols);
		if(k==e.cy)
		{
			int cr=EdRowOf(e.cx);
			if(cr>=sub)
			{
				curRow=j+cr-sub;
				curCol=EdCol(i,e.cx)-edRowCol[cr]-t.b;
				if(blk)curCol=e.bcc-edRowCol[cr]-t.b;
			}
		}
		if(g>0)
		{
			char num[16];
			snprintf(&num[0],16,"%i",k+1);
			int nl=StrLen(&num[0]);
			while(nl<g-1)
			{
				// right-aligned
				for(int q=nl;q>=0;q--)
					num[q+1]=num[q];
				num[0]=' ';
				nl++;
			}
			num[nl]=' ';
			num[nl+1]=0;
			int at=A_ED_LINENO;
			if(k==e.cy)at=A_ED_LINECUR;
			if(sub==0)TvText(t.x+1,t.y+1+j,&num[0],at);
		}
		for(int r=sub;(r<edRowN)&&(j<rows);r++)
		{
			int p=start+edRowAt[r];
			int end=start+vwLen[i];
			if(r+1<edRowN)end=start+edRowAt[r+1];
			int col=edRowCol[r];
			int base=col+t.b;
			if(g>0)
				if(r>0)TvFill(t.x+1,t.y+1+j,g,1,' ',A_ED_LINENO);
			while(p<end)
			{
				int off=p-start;
				int at=HL_TEXT;
				if(t.f)at=hlAt[off];
				// the selected text where it occurs again
				if(same&&(off<4096))
					if(edSameAt[off]==1)at=A_ED_MATCH;
				if((off>=selA)&&(off<selB))at=AT_SELECT;
				int caret=0;
				if(mk&&(off<4096))
				{
					if(edCurMk[off]&1)at=AT_SELECT;
					if(blinkOn)caret=edCurMk[off]&2;
				}
				if(inBlk&&(col>=edBC1)&&(col<edBC2))at=AT_SELECT;
				if((k==edBmY)&&(off==edBmX))
				{
					at=A_ED_FOUND;
					if(edBmY2>=0)at=A_ED_MATCH;
				}
				if((k==edBmY2)&&(off==edBmX2))at=A_ED_MATCH;
				int c=TvUtf8(vwText,p);
				int cc=col;
				// the marks of invisible characters, dim unless selected or found
				int mat=at;
				if((at==HL_TEXT)||(at==HL_COMMENT)||(at==HL_STRING))mat=A_ED_LINENO;
				if(c==9)
				{
					int next=(col/edTab+1)*edTab;
					int tc=col;
					if(at==AT_SELECT)
						while(col<next)
						{
							if(col>=base)TvPut(x0+col-base,t.y+1+j,' ',at);
							col++;
						}
					else if(inBlk)
						while(col<next)
						{
							// a block may cover part of a tab
							if((col>=base)&&(col>=edBC1)&&(col<edBC2))TvPut(x0+col-base,t.y+1+j,' ',AT_SELECT);
							col++;
						}
					col=next;
					if(edInvis&&(tc>=base)&&(tc-base<cols))
					{
						if((at==AT_SELECT)||(inBlk&&(tc>=edBC1)&&(tc<edBC2)))mat=AT_SELECT;
						TvPut(x0+tc-base,t.y+1+j,0x2192,mat);
					}
				}
				else if(edInvis&&(c==' '))
				{
					if(col>=base)TvPut(x0+col-base,t.y+1+j,0xB7,mat);
					col++;
				}
				else
				{
					if(col>=base)EdPutCell(x0+col-base,t.y+1+j,c,at);
					col++;
				}
				// another cursor, as a cell in reverse
				if(caret&&(cc>=base)&&(cc-base<cols))
				{
					int ch=c;
					if(c==9)
					{
						ch=' ';
						if(edInvis)ch=0x2192;
					}
					else if(edInvis&&(c==' '))ch=0xB7;
					EdPutCell(x0+cc-base,t.y+1+j,ch,EdCaretAt(at,edOver&&!e.ro));
				}
				// the rest of a very long line is out of sight
				if(col-base>=cols)break;
			}
			// a selected line end shows as one cell, and as a mark with the marks on
			if((r==edRowN-1)&&(col>=base)&&(col-base<cols))
			{
				int lc=' ';
				if(edInvis&&(k+1<t.d))lc=0xB6;
				int em=0;
				if(mk&&(vwLen[i]<4096))em=edCurMk[vwLen[i]];
				int la=A_ED_LINENO;
				if((selB>vwLen[i])||(em&1))la=AT_SELECT;
				if(la==AT_SELECT)TvPut(x0+col-base,t.y+1+j,lc,AT_SELECT);
				else if(lc!=' ')TvPut(x0+col-base,t.y+1+j,lc,A_ED_LINENO);
				if((em&2)&&blinkOn)
				{
					if(la!=AT_SELECT)la=A_ED_TEXT;
					TvPut(x0+col-base,t.y+1+j,lc,EdCaretAt(la,edOver&&!e.ro));
				}
			}
			// and a block goes on past the line's end
			if(inBlk&&(r==edRowN-1))
			{
				int c=col;
				if(c<edBC1)c=edBC1;
				while((c<edBC2)&&(c-base<cols))
				{
					if(c>=base)TvPut(x0+c-base,t.y+1+j,' ',AT_SELECT);
					c++;
				}
			}
			j++;
		}
		sub=0;
		k++;
	}
	if(front)
	{
		if((curRow>=0)&&(curRow<rows)&&(curCol>=0)&&(curCol<cols))
		{
			int sx=x0+curCol;
			int sy=t.y+1+curRow;
			if((sx>=clipX0)&&(sx<clipX1)&&(sy>=clipY0)&&(sy<clipY1))
			{
				tvCurX=sx;
				tvCurY=sy;
				if(tvUnder)
				{
					// drawn here, so that it has the mode's shape in any terminal, and
					// blinks with the others
					tvCurHide=1;
					if(TvBlinkOn())
					{
						int ci=sy*TV_MAXW+sx;
						TvPut(sx,sy,tvCh[ci],EdCaretAt(tvAt[ci],edOver&&!e.ro));
					}
				}
				else tvCurBig=edOver&&!e.ro;
			}
		}
	}
	// scroll bar and details live on the frame
	int mxTop=t.d-rows;
	if(mxTop<0)mxTop=0;
	int save=clipX1;
	int savey=clipY1;
	clipX1=tvW;
	if(clipX1>t.x+t.w)clipX1=t.x+t.w;
	clipY1=tvH-1;
	if(front)
	{
		// only when the text is longer than the window
		if(t.d>rows)TvVBar(t.x+t.w-1,t.y+1,rows,t.a,mxTop,A_ED_SCROLL);
		char pos[40];
		int pc=EdCol(t.c+e.cy,e.cx);
		if(blk)pc=e.bcc;
		snprintf(&pos[0],40," %i:%i ",e.cy+1,pc+1);
		int after=TvText(t.x+3,t.y+t.h-1,&pos[0],A_WIN_FRAME);
		// without underlines the terminal's cursor stands in, and it may not change its
		// shape, so the mode shows here too
		if(!e.ro&&!tvUnder)
		{
			if(edOver)after=TvText(after,t.y+t.h-1,"O ",A_WIN_FRAME);
			else after=TvText(after,t.y+t.h-1,"I ",A_WIN_FRAME);
		}
		if(edCurN[win]>0)
		{
			char nc[24];
			snprintf(&nc[0],24,"%i cursors ",edCurN[win]+1);
			after=TvText(after,t.y+t.h-1,&nc[0],A_WIN);
		}
		if(e.mark==1)after=TvText(after,t.y+t.h-1,"Selecting ",A_WIN);
		if(e.mark==2)after=TvText(after,t.y+t.h-1,"Selecting a block ",A_WIN);
		if(e.ro)TvText(after,t.y+t.h-1,"Read only ",A_WIN);
	}
	if(EdModified(win))
		TvPut(t.x+1,t.y+t.h-1,'*',A_WIN);
	clipX1=save;
	clipY1=savey;
}

void ViewerClamp(TWin& t)
{
	int mxTop=t.d-(t.h-2);
	if(mxTop<0)mxTop=0;
	if(t.a>mxTop)t.a=mxTop;
	if(t.a<0)t.a=0;
	if(t.b<0)t.b=0;
	t.e=0;
}

// Up and down keep aiming at the column they started from.
void EdMoveLines(int win, int dy, int extend)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(edWrap)
	{
		// by rows on the screen
		int cols=EdCols(t);
		int y=e.cy;
		EdWrapLine(t.c+y,cols);
		int r=EdRowOf(e.cx);
		if(e.want<0)e.want=EdCol(t.c+y,e.cx)-edRowCol[r];
		while(dy<0)
		{
			if(r>0)r--;
			else if(y>0)
			{
				y--;
				EdWrapLine(t.c+y,cols);
				r=edRowN-1;
			}
			dy++;
		}
		while(dy>0)
		{
			if(r<edRowN-1)r++;
			else if(y<t.d-1)
			{
				y++;
				EdWrapLine(t.c+y,cols);
				r=0;
			}
			dy--;
		}
		int want=e.want;
		EdMoveTo(win,y,EdByteInRow(t.c+y,r,want),extend);
		e.want=want;
		return;
	}
	if(e.want<0)e.want=EdCol(t.c+e.cy,e.cx);
	int y=e.cy+dy;
	if(y<0)y=0;
	if(y>=t.d)y=t.d-1;
	int want=e.want;
	EdMoveTo(win,y,EdByteAt(t.c+y,want),extend);
	e.want=want;
}

// Cursor keys. Returns 1 if it was one.
int EdNavKey(int win, int key)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int shift=evMod&MOD_SHIFT;
	int ctrl=evMod&MOD_CTRL;
	int rows=t.h-2;
	int i=t.c+e.cy;
	// after F3 the keys select without Shift, for terminals that keep Shift+Up and
	// the like for themselves
	if(e.mark==1)shift=1;
	if((shift&&(evMod&MOD_ALT))||(e.mark==2))
	{
		if(key==K_PGUP)
		{
			t.a=t.a-rows;
			ViewerClamp(t);
		}
		if(key==K_PGDN)
		{
			t.a=t.a+rows;
			ViewerClamp(t);
		}
		return EdBlockKey(win,key);
	}
	if(key==K_UP)
		EdMoveLines(win,-1,shift);
	else if(key==K_DOWN)
		EdMoveLines(win,1,shift);
	else if(key==K_PGUP)
	{
		t.a=t.a-rows;
		ViewerClamp(t);
		EdMoveLines(win,-rows,shift);
	}
	else if(key==K_PGDN)
	{
		t.a=t.a+rows;
		ViewerClamp(t);
		EdMoveLines(win,rows,shift);
	}
	else if(key==K_LEFT)
	{
		e.want=-1;
		if(ctrl)EdWordLeft(win,shift);
		else if(e.sel&&!shift)
		{
			EdSelRange(e);
			EdMoveTo(win,edY1,edX1,0);
		}
		else if(e.cx>0)
		{
			int p=vwLine[i];
			int q=p;
			int end=p+e.cx;
			int prev=p;
			while(q<end)
			{
				prev=q;
				TvUtf8(vwText,q);
			}
			EdMoveTo(win,e.cy,prev-p,shift);
		}
		else if(e.cy>0)
			EdMoveTo(win,e.cy-1,vwLen[i-1],shift);
	}
	else if(key==K_RIGHT)
	{
		e.want=-1;
		if(ctrl)EdWordRight(win,shift);
		else if(e.sel&&!shift)
		{
			EdSelRange(e);
			EdMoveTo(win,edY2,edX2,0);
		}
		else if(e.cx<vwLen[i])
		{
			int q=vwLine[i]+e.cx;
			int from=q;
			TvUtf8(vwText,q);
			EdMoveTo(win,e.cy,e.cx+q-from,shift);
		}
		else if(e.cy<t.d-1)
			EdMoveTo(win,e.cy+1,0,shift);
	}
	else if(key==K_HOME)
	{
		e.want=-1;
		if(ctrl)EdMoveTo(win,0,0,shift);
		else
		{
			// first to the indentation, then to the very start
			int p=vwLine[i];
			int n=0;
			while(n<vwLen[i])
			{
				int c=vwText[p+n];
				if((c!=' ')&&(c!=9))break;
				n++;
			}
			if(e.cx==n)n=0;
			EdMoveTo(win,e.cy,n,shift);
		}
	}
	else if(key==K_END)
	{
		e.want=-1;
		if(ctrl)EdMoveTo(win,t.d-1,vwLen[t.c+t.d-1],shift);
		else EdMoveTo(win,e.cy,vwLen[i],shift);
	}
	else return 0;
	return 1;
}

// A closing brace typed on a line of only indentation takes one level away first.
// Returns 1 if it did.
int EdDedent(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if((t.f!=LANG_C)||e.sel||(e.cx==0))return 0;
	int p=vwLine[t.c+e.cy];
	for(int k=0;k<e.cx;k++)
	{
		int c=vwText[p+k];
		if((c!=' ')&&(c!=9))return 0;
	}
	int n=1;
	if(vwText[p+e.cx-1]==' ')
	{
		n=0;
		while((n<edTab)&&(n<e.cx))
		{
			if(vwText[p+e.cx-1-n]!=' ')break;
			n++;
		}
	}
	EdNewGroup(e);
	if(!EdDelete(win,e.cy,e.cx-n,e.cy,e.cx))
	{
		EdShowErr();
		return 0;
	}
	EdSetCursor(win,e.cy,e.cx-n);
	return 1;
}

// ---------------------------------------------------------------- more cursors

void EdMouseTo(int win, int x, int y, int extend);

int edOrd[ED_MAXCUR+1];
int edCurTmp[(ED_MAXCUR+1)*CU_SIZE];

// Puts the cursors in text order and makes one of those that meet: at the same place,
// or with selections that overlap or touch a bare cursor. ed[win] keeps its cursor,
// joined with the others that meet it.
void EdCurTidy(int win)
{
	int n=edCurN[win];
	if(n==0)return;
	int* c=edCur[win];
	EdCurStore(win,n);
	int m=n+1;
	for(int i=0;i<m;i++)
		edOrd[i]=i;
	// by where they start; they are mostly in order already
	for(int i=1;i<m;i++)
	{
		int v=edOrd[i];
		EdCurSpan(c,v*CU_SIZE);
		int vy=cuY1;
		int vx=cuX1;
		int j=i-1;
		while(j>=0)
		{
			EdCurSpan(c,edOrd[j]*CU_SIZE);
			if(EdPosCmp(cuY1,cuX1,vy,vx)<=0)break;
			edOrd[j+1]=edOrd[j];
			j--;
		}
		edOrd[j+1]=v;
	}
	int k=0;
	int prim=0;
	int ly1=0;
	int lx1=0;
	int ly2=0;
	int lx2=0;
	for(int i=0;i<m;i++)
	{
		int s=edOrd[i];
		int o=s*CU_SIZE;
		EdCurSpan(c,o);
		if(k>0)
		{
			int cmp=EdPosCmp(cuY1,cuX1,ly2,lx2);
			int empty=(cuY1==cuY2)&&(cuX1==cuX2);
			int lastEmpty=(ly1==ly2)&&(lx1==lx2);
			if((cmp<0)||((cmp==0)&&(empty||lastEmpty)))
			{
				// one selection over both, the way the earlier one points
				int lo=(k-1)*CU_SIZE;
				if(EdPosCmp(cuY2,cuX2,ly2,lx2)>0)
				{
					ly2=cuY2;
					lx2=cuX2;
				}
				int back=edCurTmp[lo+CU_SEL]&&(EdPosCmp(edCurTmp[lo+CU_Y],edCurTmp[lo+CU_X],edCurTmp[lo+CU_AY],edCurTmp[lo+CU_AX])<0);
				if(back)
				{
					edCurTmp[lo+CU_Y]=ly1;
					edCurTmp[lo+CU_X]=lx1;
					edCurTmp[lo+CU_AY]=ly2;
					edCurTmp[lo+CU_AX]=lx2;
				}
				else
				{
					edCurTmp[lo+CU_Y]=ly2;
					edCurTmp[lo+CU_X]=lx2;
					edCurTmp[lo+CU_AY]=ly1;
					edCurTmp[lo+CU_AX]=lx1;
				}
				edCurTmp[lo+CU_SEL]=(ly1!=ly2)||(lx1!=lx2);
				if(s==n)prim=k-1;
				continue;
			}
		}
		int to=k*CU_SIZE;
		for(int f=0;f<CU_SIZE;f++)
			edCurTmp[to+f]=c[o+f];
		if(s==n)prim=k;
		ly1=cuY1;
		lx1=cuX1;
		ly2=cuY2;
		lx2=cuX2;
		k++;
	}
	int j=0;
	for(int i=0;i<k;i++)
	{
		if(i==prim)EdCurGet(win,&edCurTmp[0],i*CU_SIZE);
		else
		{
			for(int f=0;f<CU_SIZE;f++)
				c[j*CU_SIZE+f]=edCurTmp[i*CU_SIZE+f];
			j++;
		}
	}
	edCurN[win]=j;
}

// How many of the other cursors come before the one in ed[win].
int EdCurRank(int win)
{
	TEdit& e=ed[win];
	int n=edCurN[win];
	int* c=edCur[win];
	int ey=e.cy;
	int ex=e.cx;
	if(e.sel)
		if(EdPosCmp(e.ay,e.ax,ey,ex)<0)
		{
			ey=e.ay;
			ex=e.ax;
		}
	int r=0;
	while(r<n)
	{
		EdCurSpan(c,r*CU_SIZE);
		if(EdPosCmp(cuY1,cuX1,ey,ex)>0)break;
		r++;
	}
	return r;
}

// The slot of the cursor that is r-th in the text, with ed[win]'s in slot n (rank pr).
int EdCurSlot(int r, int n, int pr)
{
	if(r<pr)return r;
	if(r==pr)return n;
	return r-1;
}

#define OP_NAV 1     // a cursor key
#define OP_TYPE 2    // typing the text
#define OP_BACK 3
#define OP_DEL 4
#define OP_ENTER 5
#define OP_DELSEL 6  // the selection goes
#define OP_PUT 7     // the text in place of the selection
#define OP_PART 8    // each cursor its own line of the text
#define OP_WORD 9    // select the word there
int edPartAt[ED_MAXCUR+2];   // where each cursor's line of the text starts, for OP_PART

// Does op at every cursor, ed[win]'s last, so that it is the one the window follows.
// The edits are one step to undo, and an error shows once.
void EdEach(int win, int op, int key, char* text, int n)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdCurReady(win);
	int m=edCurN[win];
	int* c=edCur[win];
	int pr=EdCurRank(win);
	EdCurStore(win,m);
	edCurN[win]=m+1;
	int a=t.a;
	int b=t.b;
	int te=t.e;
	edMultiG=-2;
	if(edPadGroup>=0)edMultiG=edPadGroup;
	edPadGroup=-1;
	edErrHold=1;
	edErrSeen=0;
	for(int s=0;s<=m;s++)
	{
		edCurAt=s;
		EdCurLoad(win,s);
		int rank=s;
		if(s==m)rank=pr;
		else if(s>=pr)rank=s+1;
		if(op==OP_NAV)EdNavKey(win,key);
		else if(op==OP_TYPE)
		{
			if(key=='}')EdDedent(win);
			EdType(win,text,n,key==' ');
		}
		else if(op==OP_BACK)EdEraseBack(win);
		else if(op==OP_DEL)EdEraseForward(win);
		else if(op==OP_ENTER)EdEnter(win);
		else if(op==OP_WORD)
		{
			if(!e.sel)EdSelectWord(win);
		}
		else if(op==OP_DELSEL)
		{
			if(!EdDeleteSel(win))EdShowErr();
		}
		else if(op==OP_PUT)
		{
			if(!EdPutText(win,text,n))EdShowErr();
		}
		else if(op==OP_PART)
		{
			int p=edPartAt[rank];
			int q=edPartAt[rank+1]-1;
			if(!EdPutText(win,&text[p],q-p))EdShowErr();
		}
		EdCurStore(win,s);
		// only ed[win]'s cursor scrolls the window
		if(s<m)
		{
			t.a=a;
			t.b=b;
			t.e=te;
		}
	}
	edCurAt=-1;
	edMultiG=-1;
	edErrHold=0;
	edCurN[win]=m;
	EdCurLoad(win,m);
	EdCurTidy(win);
	if(edErrSeen)EdShowErr();
}

// Adds a cursor: the one in ed[win] joins the others, and ed[win] takes y,x.
int EdCurAdd(int win, int y, int x)
{
	TEdit& e=ed[win];
	EdCurReady(win);
	int n=edCurN[win];
	if(n>=ED_MAXCUR)
	{
		char msg[80];
		snprintf(&msg[0],80,"There can be no more than %i cursors.",ED_MAXCUR+1);
		TvMessage("Editor",&msg[0],0);
		return 0;
	}
	if(e.block)
	{
		e.block=0;
		e.sel=0;
	}
	e.mark=0;
	EdCurStore(win,n);
	edCurN[win]=n+1;
	e.cy=y;
	e.cx=x;
	e.sel=0;
	e.want=-1;
	return 1;
}

// Ctrl+Alt+Up and Down: a new cursor on the line above or below, in the same column.
void EdCurAddLine(int win, int dy)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int y=e.cy+dy;
	if((y<0)||(y>=t.d))return;
	int want=e.want;
	if(want<0)want=EdCol(t.c+e.cy,e.cx);
	if(e.sel&&e.block)want=e.bcc;
	if(!EdCurAdd(win,y,EdByteAt(t.c+y,want)))return;
	e.want=want;
	EdCurTidy(win);
	EdReveal(win);
}

// Ctrl+click: a cursor there, or none if there was one.
void EdCurClick(int win, int x, int y)
{
	TEdit& e=ed[win];
	EdCurReady(win);
	if(e.block)
	{
		e.block=0;
		e.sel=0;
	}
	e.mark=0;
	int n=edCurN[win];
	int* c=edCur[win];
	EdCurStore(win,n);
	int oy=e.cy;
	int ox=e.cx;
	EdMouseTo(win,x,y,0);
	if((e.cy==oy)&&(e.cx==ox))
	{
		// on ed[win]'s own: the last of the others takes its place
		if(n>0)
		{
			EdCurLoad(win,n-1);
			edCurN[win]=n-1;
		}
		else EdCurLoad(win,n);
		EdReveal(win);
		return;
	}
	for(int s=0;s<n;s++)
		if((c[s*CU_SIZE+CU_Y]==e.cy)&&(c[s*CU_SIZE+CU_X]==e.cx))
		{
			for(int k=s*CU_SIZE;k<n*CU_SIZE;k++)
				c[k]=c[k+CU_SIZE];
			edCurN[win]=n-1;
			EdCurLoad(win,n-1);
			EdReveal(win);
			return;
		}
	if(n>=ED_MAXCUR)
	{
		EdCurLoad(win,n);
		EdCurAdd(win,0,0);   // says why
		return;
	}
	edCurN[win]=n+1;
	EdCurTidy(win);
}

// Ctrl+D: selects the word at the cursor (at each, with more), or with one line's text
// selected, adds a cursor that selects where it occurs next (after the last one, from
// the top again at the end).
void EdAddNext(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(e.block)
	{
		e.block=0;
		e.sel=0;
	}
	if(!e.sel)
	{
		if(edCurN[win]>0)EdEach(win,OP_WORD,0,"",0);
		else EdSelectWord(win);
		return;
	}
	EdSelRange(e);
	if(edY1!=edY2)return;
	int n=edX2-edX1;
	if((n<=0)||(n>255))return;
	char pat[256];
	int sp=vwLine[t.c+edY1]+edX1;
	for(int k=0;k<n;k++)
		pat[k]=vwText[sp+k];
	EdCurReady(win);
	int* c=edCur[win];
	int m=edCurN[win];
	// from after the last cursor in the text
	int y=edY2;
	int x=edX2;
	if(m>0)
	{
		EdCurSpan(c,(m-1)*CU_SIZE);
		if(EdPosCmp(cuY2,cuX2,y,x)>0)
		{
			y=cuY2;
			x=cuX2;
		}
	}
	for(int pass=0;pass<=t.d;pass++)
	{
		int i=t.c+y;
		int p=vwLine[i];
		int len=vwLen[i];
		while(x+n<=len)
		{
			int ok=1;
			for(int k=0;k<n;k++)
				if(vwText[p+x+k]!=pat[k])
				{
					ok=0;
					break;
				}
			if(ok)
			{
				// one a cursor has already
				int taken=(y==edY1)&&(x==edX1);
				for(int s=0;(s<m)&&!taken;s++)
				{
					EdCurSpan(c,s*CU_SIZE);
					if((cuY1==y)&&(cuX1==x)&&(cuY2==y)&&(cuX2==x+n))taken=1;
				}
				if(!taken)
				{
					if(!EdCurAdd(win,y,x+n))return;
					e.ay=y;
					e.ax=x;
					e.sel=1;
					EdCurTidy(win);
					EdReveal(win);
					return;
				}
				x=x+n;
			}
			else x++;
		}
		y++;
		x=0;
		if(y>=t.d)y=0;
	}
}

// The block becomes a cursor on each of its lines, selecting that line's part of it.
// With pad, lines that end before the block get spaces up to it, for typing. 0 if the
// block has too many lines.
int EdBlockToCursors(int win, int pad)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	EdBlockRange(e);
	int y1=edBY1;
	int y2=edBY2;
	int c1=edBC1;
	int c2=edBC2;
	int back=(e.bcc<e.bac);
	int cy=e.cy;
	if(y2-y1>ED_MAXCUR)return 0;
	EdCurReady(win);
	e.block=0;
	e.sel=0;
	e.mark=0;
	if(pad)
	{
		EdNewGroup(e);
		char sp[4100];
		for(int y=y1;y<=y2;y++)
		{
			int w=EdCol(t.c+y,vwLen[t.c+y]);
			if(w<c1)
			{
				int k=c1-w;
				if(k>4000)k=4000;
				for(int q=0;q<k;q++)
					sp[q]=' ';
				if(!EdInsert(win,y,vwLen[t.c+y],&sp[0],k))
				{
					EdShowErr();
					break;
				}
			}
		}
		// the typing that follows goes in the same step to undo
		e.lastKind=1;
		edPadGroup=edGroup;
	}
	int* c=edCur[win];
	int k=0;
	for(int y=y1;y<=y2;y++)
	{
		int xa=EdByteAt(t.c+y,c1);
		int xb=EdByteAt(t.c+y,c2);
		int o=k*CU_SIZE;
		if(y==cy)o=ED_MAXCUR*CU_SIZE;
		c[o+CU_Y]=y;
		c[o+CU_AY]=y;
		c[o+CU_X]=xb;
		c[o+CU_AX]=xa;
		if(back)
		{
			c[o+CU_X]=xa;
			c[o+CU_AX]=xb;
		}
		c[o+CU_SEL]=(xb>xa);
		c[o+CU_WANT]=-1;
		if(y!=cy)k++;
	}
	EdCurLoad(win,ED_MAXCUR);
	edCurN[win]=k;
	EdCurTidy(win);
	return 1;
}

// A cursor at the end of each line of a selection of more than one line (the last
// one where the selection ends), or on each line of a block.
void EdLinesToCursors(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	if(!e.sel)return;
	if(e.block)
	{
		if(!EdBlockToCursors(win,0))TvMessage("Editor","The block has too many lines.",0);
		return;
	}
	EdSelRange(e);
	int y1=edY1;
	int y2=edY2;
	int x2=edX2;
	if(y1==y2)return;
	if(y2-y1>ED_MAXCUR)
	{
		TvMessage("Editor","The selection has too many lines.",0);
		return;
	}
	EdCurReady(win);
	int* c=edCur[win];
	int k=0;
	for(int y=y1;y<y2;y++)
	{
		int o=k*CU_SIZE;
		c[o+CU_Y]=y;
		c[o+CU_X]=vwLen[t.c+y];
		c[o+CU_AY]=y;
		c[o+CU_AX]=0;
		c[o+CU_SEL]=0;
		c[o+CU_WANT]=-1;
		k++;
	}
	edCurN[win]=k;
	EdSetCursor(win,y2,x2);
	EdCurTidy(win);
	EdReveal(win);
}

// Tab and Shift+Tab on the lines of all the cursors' selections, each line once.
void EdCurIndent(int win, int dir)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int m=edCurN[win];
	int* c=edCur[win];
	int pr=EdCurRank(win);
	EdCurStore(win,m);
	edCurN[win]=m+1;
	EdNewGroup(e);
	char tab[2];
	tab[0]=9;
	tab[1]=0;
	int done=-1;
	for(int r=0;r<=m;r++)
	{
		EdCurSpan(c,EdCurSlot(r,m,pr)*CU_SIZE);
		int y1=cuY1;
		int y2=cuY2;
		if((cuX2==0)&&(y2>y1))y2--;
		if(y1<=done)y1=done+1;
		for(int y=y1;y<=y2;y++)
		{
			int i=t.c+y;
			if(dir>0)
			{
				if(vwLen[i]>0)
					if(!EdInsert(win,y,0,&tab[0],1))
					{
						EdShowErr();
						break;
					}
			}
			else
			{
				int p=vwLine[i];
				int n=0;
				int first=vwText[p];
				if(first==9)n=1;
				else
					while(n<edTab)
					{
						int ch=vwText[p+n];
						if(ch!=' ')break;
						n++;
					}
				if(n>0)EdDelete(win,y,0,y,n);
			}
		}
		if(y2>done)done=y2;
	}
	EdNewGroup(e);
	edCurN[win]=m;
	EdCurLoad(win,m);
	EdCurTidy(win);
}

// Copies the cursors' selections, one line each, in the order of the text. 0 if none
// has a selection or they are too large.
int EdCurCopy(int win)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int m=edCurN[win];
	int* c=edCur[win];
	int pr=EdCurRank(win);
	EdCurStore(win,m);
	int any=0;
	for(int s=0;s<=m;s++)
		if(c[s*CU_SIZE+CU_SEL])any=1;
	if(!any)return 0;
	int n=0;
	for(int r=0;r<=m;r++)
	{
		EdCurSpan(c,EdCurSlot(r,m,pr)*CU_SIZE);
		int len=EdTextLen(t,cuY1,cuX1,cuY2,cuX2);
		if(n+len+1>ED_CLIPMAX)
		{
			TvMessage("Copy","The selections are too large for the clipboard.",0);
			return 0;
		}
		EdGetText(t,cuY1,cuX1,cuY2,cuX2,&edClip[n]);
		n=n+len;
		if(r<m)
		{
			edClip[n]=10;
			n++;
		}
	}
	edClipN=n;
	edClipBlock=0;
	clip_set(edClip,n);
	return 1;
}

// Pastes at every cursor: a line each when the text has as many lines as there are
// cursors, else all of it at each.
void EdCurPaste(int win, char* s, int n)
{
	TEdit& e=ed[win];
	int m=edCurN[win];
	int lines=1;
	for(int i=0;i<n;i++)
		if(s[i]==10)lines++;
	EdNewGroup(e);
	if(lines==m+1)
	{
		int k=1;
		edPartAt[0]=0;
		for(int i=0;i<n;i++)
			if(s[i]==10)
			{
				edPartAt[k]=i+1;
				k++;
			}
		edPartAt[k]=n+1;
		EdEach(win,OP_PART,0,s,n);
	}
	else EdEach(win,OP_PUT,0,s,n);
	EdNewGroup(e);
	EdAfterEdit(win);
}

// The keys of a window with more cursors. Returns 1 if it took the key.
int EdCurKey(int win, int key)
{
	TEdit& e=ed[win];
	int nav=(key==K_UP)||(key==K_DOWN)||(key==K_LEFT)||(key==K_RIGHT)||(key==K_HOME)||(key==K_END)||(key==K_PGUP)||(key==K_PGDN);
	if(nav)
	{
		if(((evMod&MOD_SHIFT)&&(evMod&MOD_ALT))||(e.mark==2))
		{
			// a block is for one cursor
			EdCurClear(win);
			return EdNavKey(win,key);
		}
		EdEach(win,OP_NAV,key,"",0);
		EdReveal(win);
		return 1;
	}
	if(key==K_ESC)
	{
		if(e.mark)e.mark=0;
		else EdCurClear(win);
		return 1;
	}
	e.mark=0;
	if(e.ro)
		return (key==K_ENTER)||(key==K_TAB)||(key==K_BTAB)||(key==K_BACKSPACE)||(key==K_DEL)||((key>=32)&&(key<127));
	char one[2];
	one[0]=key;
	one[1]=0;
	if(key==K_BACKSPACE)EdEach(win,OP_BACK,0,"",0);
	else if(key==K_DEL)EdEach(win,OP_DEL,0,"",0);
	else if(key==K_ENTER)EdEach(win,OP_ENTER,0,"",0);
	else if(key==K_BTAB)EdCurIndent(win,-1);
	else if(key==K_TAB)
	{
		int lines=e.sel&&(e.ay!=e.cy);
		int* c=edCur[win];
		for(int s=0;s<edCurN[win];s++)
			if(c[s*CU_SIZE+CU_SEL]&&(c[s*CU_SIZE+CU_AY]!=c[s*CU_SIZE+CU_Y]))lines=1;
		if(lines)EdCurIndent(win,1);
		else
		{
			one[0]=9;
			EdEach(win,OP_TYPE,9,&one[0],1);
		}
	}
	else if(evUtfN>0)EdEach(win,OP_TYPE,0,&evUtf[0],evUtfN);
	else if((key>=32)&&(key<127))EdEach(win,OP_TYPE,key,&one[0],1);
	else return 0;
	EdAfterEdit(win);
	return 1;
}

int ViewerKey(int win, int key)
{
	TEdit& e=ed[win];
	if((key==K_INS)&&(evMod==0))
	{
		// insert or overwrite, for all editor windows
		edOver=1-edOver;
		return 1;
	}
	if(((key==K_UP)||(key==K_DOWN))&&((evMod&(MOD_CTRL|MOD_ALT|MOD_SHIFT))==(MOD_CTRL|MOD_ALT)))
	{
		if(key==K_UP)EdCurAddLine(win,-1);
		else EdCurAddLine(win,1);
		return 1;
	}
	if(edCurN[win]>0)return EdCurKey(win,key);
	// typing on a block types on each of its lines
	if(e.sel&&e.block&&!e.ro)
	{
		int typing=(evUtfN>0)||((key>=32)&&(key<127));
		if(typing||(key==K_BACKSPACE)||(key==K_DEL))
			if(EdBlockToCursors(win,typing))return EdCurKey(win,key);
	}
	if(EdNavKey(win,key))return 1;
	if(key==K_ESC)
		if(e.mark)
		{
			e.mark=0;
			return 1;
		}
	e.mark=0;
	if(e.ro)
		return (key==K_ENTER)||(key==K_TAB)||(key==K_BTAB)||(key==K_BACKSPACE)||(key==K_DEL)||((key>=32)&&(key<127));
	if(key==K_BACKSPACE)EdEraseBack(win);
	else if(key==K_DEL)EdEraseForward(win);
	else if(key==K_ENTER)EdEnter(win);
	else if(key==K_BTAB)EdUnindentLines(win);
	else if(key==K_TAB)
	{
		int lines=0;
		if(e.sel)lines=(e.ay!=e.cy);
		if(lines)EdIndentLines(win);
		else
		{
			char tab[2];
			tab[0]=9;
			tab[1]=0;
			EdType(win,&tab[0],1,0);
		}
	}
	else if(evUtfN>0)EdType(win,&evUtf[0],evUtfN,0);
	else if(key=='}')
	{
		EdDedent(win);
		char one[2];
		one[0]=key;
		one[1]=0;
		EdType(win,&one[0],1,0);
	}
	else if((key>=32)&&(key<127))
	{
		char one[2];
		one[0]=key;
		one[1]=0;
		EdType(win,&one[0],1,key==' ');
	}
	else return 0;
	EdAfterEdit(win);
	return 1;
}

// The text position under window-relative x,y.
void EdMouseTo(int win, int x, int y, int extend)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	// while selecting with F3 a click moves the selection's end there
	if(e.mark==1)extend=1;
	if(e.mark==2)e.mark=0;
	int col=x-1-EdGutter(t);
	if(col<0)col=0;
	e.want=-1;
	if(edWrap)
	{
		// down the rows from the top of the window
		int cols=EdCols(t);
		int ly=t.a;
		int r=t.e;
		EdWrapLine(t.c+ly,cols);
		if(r>=edRowN)r=edRowN-1;
		int left=y-1;
		while(left>0)
		{
			if(r<edRowN-1)r++;
			else if(ly<t.d-1)
			{
				ly++;
				EdWrapLine(t.c+ly,cols);
				r=0;
			}
			else break;
			left--;
		}
		if(y<1)r=0;
		EdMoveTo(win,ly,EdByteInRow(t.c+ly,r,col),extend);
		return;
	}
	int ly=t.a+y-1;
	if(ly<0)ly=0;
	if(ly>=t.d)ly=t.d-1;
	col=col+t.b;
	EdMoveTo(win,ly,EdByteAt(t.c+ly,col),extend);
}

int ViewerMouse(int win, int ev, int x, int y)
{
	TWin& t=tvWin[win];
	TEdit& e=ed[win];
	int rows=t.h-2;
	if(ev==EV_WHEEL)
	{
		if(evWheel>0)t.a=t.a-3;
		else t.a=t.a+3;
		ViewerClamp(t);
		return 1;
	}
	if(ev==EV_MDOWN)
	{
		edDrag=0;
		// the frame cell is outside the interior, so the bar is at column w-1
		if(x==t.w-1)
		{
			int mxTop=t.d-rows;
			if(mxTop<0)mxTop=0;
			int h=TvVBarHit(1,rows,t.a,mxTop,y);
			if(h==2)
			{
				edDrag=1;
				TvCaptureMouse(win);
			}
			if(h==0)t.a--;
			if(h==1)t.a=t.a-rows;
			if(h==3)t.a=t.a+rows;
			if(h==4)t.a++;
			ViewerClamp(t);
		}
		else if((x>=1)&&(x<t.w-1)&&(y>=1)&&(y<t.h-1)&&(evMod&(MOD_CTRL|MOD_ALT)))
		{
			// Ctrl+click adds a cursor, or takes one away; Alt+click too, for terminals
			// that keep Ctrl+click (xterm's menu)
			edClickX=-1;
			EdCurClick(win,x,y);
		}
		else if((x>=1)&&(x<t.w-1)&&(y>=1)&&(y<t.h-1))
		{
			EdCurClear(win);
			float now=Time();
			int twice=(x==edClickX)&&(y==edClickY)&&(now-edClickTime<0.4);
			edClickX=x;
			edClickY=y;
			edClickTime=now;
			EdMouseTo(win,x,y,0);
			if(twice)
			{
				edClickX=-1;
				EdSelectWord(win);
			}
			else
			{
				edDrag=2;
				TvCaptureMouse(win);
			}
		}
		return 1;
	}
	if(ev==EV_MDRAG)
	{
		// only arrives after TvCaptureMouse
		if(edDrag==1)
		{
			int mxTop=t.d-rows;
			if(mxTop<0)mxTop=0;
			t.a=TvVBarPos(1,rows,mxTop,y);
		}
		else if(edDrag==2)
		{
			if(!e.sel)
			{
				e.ay=e.cy;
				e.ax=e.cx;
			}
			EdMouseTo(win,x,y,1);
		}
		return 1;
	}
	return 0;
}

int EdPaste(int win, char* s, int n)
{
	if(tvWin[win].type!=W_VIEW)return 0;
	TEdit& e=ed[win];
	if(e.ro)return 1;
	if(tvPasteLost)
	{
		TvMessage("Paste","The pasted text is too large.",0);
		return 1;
	}
	if(edCurN[win]>0)
	{
		EdCurPaste(win,s,n);
		return 1;
	}
	EdNewGroup(e);
	if(!EdPutText(win,s,n))EdShowErr();
	EdNewGroup(e);
	EdAfterEdit(win);
	return 1;
}

// The menu commands that act on the front window. Returns 1 if it was one.
int EdCommand(int cmd)
{
	if(cmd==CM_NEW)
	{
		EdNewFile("");
		return 1;
	}
	if((cmd<CM_SAVE)||(cmd>CM_CURSLINES))return 0;
	int win=TvTop();
	if(win<0)return 1;
	if(tvWin[win].type!=W_VIEW)return 1;
	TEdit& e=ed[win];
	if(cmd==CM_ADDNEXT)
	{
		e.mark=0;
		EdAddNext(win);
		return 1;
	}
	if(cmd==CM_CURSLINES)
	{
		e.mark=0;
		EdLinesToCursors(win);
		return 1;
	}
	if(edCurN[win]>0)
	{
		// copy, cut and paste work at all the cursors, the rest at the one
		if(cmd==CM_COPY)
		{
			EdCurCopy(win);
			return 1;
		}
		if(((cmd==CM_CUT)||(cmd==CM_PASTE))&&!e.ro)
		{
			e.mark=0;
			if(cmd==CM_CUT)
			{
				if(EdCurCopy(win))
				{
					EdNewGroup(e);
					EdEach(win,OP_DELSEL,0,"",0);
					EdNewGroup(e);
					EdAfterEdit(win);
				}
			}
			else if(EdClipFetch())
				if(edClipN>0)EdCurPaste(win,edClip,edClipN);
			return 1;
		}
		if((cmd!=CM_SAVE)&&(cmd!=CM_SAVEAS))EdCurClear(win);
	}
	if((cmd==CM_MARKSEL)||(cmd==CM_MARKBLK))
	{
		int want=1;
		if(cmd==CM_MARKBLK)want=2;
		// a second press stops, and the selection stays; the first starts afresh
		if(e.mark==want)e.mark=0;
		else
		{
			if(e.sel)
			{
				if(e.block)e.cx=EdByteAt(tvWin[win].c+e.cy,e.bcc);
				e.sel=0;
				e.block=0;
			}
			e.mark=want;
		}
		return 1;
	}
	e.mark=0;
	if(cmd==CM_SAVE)EdSave(win);
	else if(cmd==CM_SAVEAS)
	{
		if(e.ro)TvMessage("Save as","This window is read-only.",0);
		else RunSaveAs(win);
	}
	else if(cmd==CM_COPY)EdCopy(win);
	else if(cmd==CM_SELALL)
	{
		TWin& t=tvWin[win];
		e.ay=0;
		e.ax=0;
		e.cy=t.d-1;
		e.cx=vwLen[t.c+t.d-1];
		e.sel=(t.d>1)||(e.cx>0);
		e.block=0;
		e.want=-1;
		e.lastKind=0;
		EdReveal(win);
	}
	else if(cmd==CM_FIND)RunFind(win,0);
	else if(cmd==CM_FINDNEXT)
	{
		if(edFind[0]==0)RunFind(win,0);
		else EdFindNext(win);
	}
	else if(cmd==CM_GOTO)RunGoto(win);
	else if(cmd==CM_MATCH)
	{
		EdFindBrackets(win);
		if(edBmY2>=0)EdMoveTo(win,edBmY2,edBmX2,0);
	}
	else if(e.ro)
		TvMessage("Editor","This window is read-only.",0);
	else if(cmd==CM_UNDO)
	{
		if(EdUndo(win))EdReveal(win);
	}
	else if(cmd==CM_REDO)
	{
		if(EdRedo(win))EdReveal(win);
	}
	else if(cmd==CM_CUT)
	{
		if(e.sel&&e.block)
		{
			if(EdBlockCopy(win))
			{
				EdNewGroup(e);
				if(!EdDeleteSel(win))EdShowErr();
				EdNewGroup(e);
				EdAfterEdit(win);
			}
		}
		else if(e.sel)
		{
			EdCopy(win);
			EdSelRange(e);
			int n=EdTextLen(tvWin[win],edY1,edX1,edY2,edX2);
			if(n<=ED_CLIPMAX)
			{
				EdNewGroup(e);
				if(!EdDeleteSel(win))EdShowErr();
				EdNewGroup(e);
				EdAfterEdit(win);
			}
		}
	}
	else if(cmd==CM_PASTE)
	{
		if(!EdClipFetch())return 1;
		if((edClipN>0)&&edClipBlock)
		{
			// a copied block goes in as a block, at the cursor's column
			EdNewGroup(e);
			int ok=EdDeleteSel(win);
			if(ok)ok=EdBlockPaste(win,edClip,edClipN);
			if(!ok)EdShowErr();
			EdNewGroup(e);
			EdAfterEdit(win);
		}
		else if(edClipN>0)
		{
			EdNewGroup(e);
			if(!EdPutText(win,edClip,edClipN))EdShowErr();
			EdNewGroup(e);
			EdAfterEdit(win);
		}
	}
	else if(cmd==CM_REPLACE)RunFind(win,1);
	return 1;
}

void EdInit()
{
	vwText=malloc(VW_POOL+16);
	vwSpare=malloc(VW_POOL+16);
	vwLine=malloc(VW_MAXLINES*4);
	vwLen=malloc(VW_MAXLINES*4);
	vwCap=malloc(VW_MAXLINES*4);
	vwState=malloc(VW_MAXLINES*4);
	edClip=malloc(ED_CLIPMAX+1);
	edFind[0]=0;
	edRepl[0]=0;
	for(int i=0;i<TV_MAXWIN;i++)
	{
		edHasLog[i]=0;
		edCurHas[i]=0;
		edCurN[i]=0;
	}
	HlInit();
}

#endif // TVEDIT_H
