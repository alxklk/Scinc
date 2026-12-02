// term_emu_js.cpp - the terminal of ../tui/term_dl.js (an emulator on a canvas in
// a page) against a real one: escape sequences move the cursor, and the terminal
// is asked where it is (CSI 6n). With the VM in a terminal (term_dl.so) and in a
// page the program prints the same lines. See term_emu_js.md.
#define TERM_DL "../tui/term_dl"
#include "../tui/term.h"
#include <stdio.h>

char results[2000];
int resN=0;

void Note(char* s)
{
	int i=0;
	while((s[i]!=0)&&(resN<1999))
	{
		results[resN]=s[i];
		resN++;
		i++;
	}
	results[resN]=0;
}

void Out(char* s)
{
	fputs(s,stdout);
	fflush(stdout);
}

// The answer to s, up to its last byte 'end', without the leading ESC [
int Ask(char* s, int end, char* answer, int max)
{
	Out(s);
	int n=0;
	int c=term_read(2000);
	while((c>=0)&&(c!=end))
	{
		if((c!=27)&&(c!='[')&&(n<max-1))
		{
			answer[n]=c;
			n++;
		}
		c=term_read(2000);
	}
	answer[n]=0;
	return c==end;
}

int row=0;
int col=0;

// the cursor's place, 1-based, into row and col
int Where()
{
	char a[40];
	row=0;
	col=0;
	if(!Ask("\x1b[6n",'R',&a[0],40))return 0;
	int i=0;
	while((a[i]>='0')&&(a[i]<='9'))
	{
		row=row*10+a[i]-'0';
		i++;
	}
	if(a[i]==';')i++;
	while((a[i]>='0')&&(a[i]<='9'))
	{
		col=col*10+a[i]-'0';
		i++;
	}
	return 1;
}

void Check(char* what, int wantRow, int wantCol)
{
	char line[200];
	Where();
	snprintf(&line[0],200,"%s: %s\n",what,((row==wantRow)&&(col==wantCol))?"ok":"wrong");
	if((row!=wantRow)||(col!=wantCol))
		snprintf(&line[0],200,"%s: wrong, at %d;%d, not %d;%d\n",what,row,col,wantRow,wantCol);
	Note(&line[0]);
}

int main()
{
	if(!term_open())
	{
		printf("no terminal here\n");
		return 0;
	}
	int cols=term_cols();
	int rows=term_rows();
	char s[100];
	Out("\x1b[?1049h\x1b[2J");
	Out("\x1b[5;10H");
	Check("CSI H",5,10);
	Out("abc");
	Check("text moves it",5,13);
	Out("\x1b[2A\x1b[3D");
	Check("CSI A D",3,10);
	Out("\x1b[50A\x1b[500D");
	Check("held at the top left",1,1);
	Out("\x1b[4B\x1b[7C");
	Check("CSI B C",5,8);
	Out("\x1b[20G\x1b[7d");
	Check("CSI G d",7,20);
	Out("\x1b[1;1H\tX");
	Check("tab",1,10);
	Out("\x1b[3;5Hab\bc\r");
	Check("BS, CR",3,1);
	Out("\n\n");
	Check("LF",5,1);
	snprintf(&s[0],100,"\x1b[2;3H%c7\x1b[9;9H%c8",27,27);
	Out(&s[0]);
	Check("ESC 7 and 8",2,3);
	Out("\x1b[?7h");
	snprintf(&s[0],100,"\x1b[5;%dHxyz",cols-1);
	Out(&s[0]);
	Check("autowrap",6,2);
	Out("\x1b[?7l");
	snprintf(&s[0],100,"\x1b[5;%dHxyz",cols-1);
	Out(&s[0]);
	Check("no autowrap",5,cols);
	Out("\x1b[?7h");
	snprintf(&s[0],100,"\x1b[%d;1H\n\n",rows);
	Out(&s[0]);
	Check("LF on the last row",rows,1);
	Out("\x1b[3;8r");
	Check("CSI r homes",1,1);
	Out("\x1b[8;4H\n");
	Check("LF at the region's bottom",8,4);
	Out("\x1b[r\x1b[1;1H");
	Out("\x1b[4;4H\xd0\x9f\xd1\x80\xd0\xb8");
	Check("UTF-8 is one cell a character",4,7);
	Out("\x1b[38;2;10;200;30;48;5;17m\x1b[1;4mcolour\x1b[0m");
	Check("SGR moves nothing",4,13);
	char a[40];
	int da=Ask("\x1b[c",'c',&a[0],40);
	snprintf(&s[0],100,"DA1 answered: %d, starts with ?: %d\n",da,a[0]=='?');
	Note(&s[0]);
	Out("\x1b[0m\x1b[2J\x1b[?1049l");
	term_close();
	printf("%s",&results[0]);
	printf("size: %d\n",(cols>=20)&&(rows>=5));
	return 0;
}
