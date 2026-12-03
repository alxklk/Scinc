// The rules of claude/gomoku (gomoku.h) without a window: five in a row in
// each direction, overlines under both rules, and the computer winning,
// blocking a four and an open three. The VM and Node print the same.
//   Scinc gomoku_rules.cpp
#include <stdio.h>
#include "../gomoku/gomoku.h"

int bad=0;

// a point from its name: "h8" -> cell
int Pt(char* s)
{
	int c=s[0]-'a';
	int row=s[1]-'0';
	if(s[2]!=0)row=row*10+s[2]-'0';
	return (BN-row)*BN+c;
}

void PrintPt(int p)
{
	printf("%c%d",'a'+p%BN,BN-p/BN);
}

// puts stones of colour s on the points named in list (space separated)
void Put(char* list, int s)
{
	char nm[4];
	int i=0;
	while(list[i]!=0)
	{
		while(list[i]==' ')i++;
		if(list[i]==0)break;
		int k=0;
		while(list[i]!=0&&list[i]!=' ')
		{
			if(k<3)nm[k]=list[i];
			k++;
			i++;
		}
		if(k>3)k=3;
		nm[k]=0;
		Place(Pt(nm),s);
	}
}

void Expect(char* what, int got, int want)
{
	char* ok="ok";
	if(got!=want)
	{
		ok="WRONG";
		bad++;
	}
	printf("  %s: %d (expected %d) %s\n",what,got,want,ok);
}

// does colour s win by playing point p?
void WinAt(char* what, char* stonesB, char* at, int want)
{
	ClearBoard();
	Put(stonesB,1);
	int p=Pt(at);
	int w=Five(p,1);
	printf("  %s, black plays %s:",what,at);
	if(w!=0)
	{
		printf(" five from ");
		PrintPt(fiveA);
		printf(" to ");
		PrintPt(fiveB);
	}
	else printf(" no win");
	char* ok="ok";
	if(w!=want)
	{
		ok="WRONG";
		bad++;
	}
	printf(" %s\n",ok);
}

// the computer's move for colour s
int Move(int s, int lv)
{
	side=s;
	level=lv;
	seed=1234567;
	return Think();
}

// can black make two fours at once (an open four, or a double four)?
int BlackCanFourFour()
{
	for(int p=0;p<NN;p++)
	{
		if(b[p]!=0)continue;
		Place(p,1);
		int n=num4B;
		Remove(p);
		if(n>=2)return 1;
	}
	return 0;
}

int main()
{
	InitGomoku();

	printf("Five in a row, freestyle:\n");
	exact=0;
	WinAt("across, h8 i8 j8 k8","h8 i8 j8 k8","l8",1);
	WinAt("down, h4 h5 h6 h7","h4 h5 h6 h7","h8",1);
	WinAt("diagonal up, a1 b2 c3 d4","a1 b2 c3 d4","e5",1);
	WinAt("diagonal down, k15 l14 m13 n12","k15 l14 m13 n12","o11",1);
	WinAt("into the gap, d4 e4 g4 h4","d4 e4 g4 h4","f4",1);
	WinAt("four only, h8 i8 j8","h8 i8 j8","k8",0);
	WinAt("not across the edge, l8 m8 n8 o8","l8 m8 n8 o8","a7",0);

	printf("Overlines (six in a row: c8 d8 e8 g8 h8, then f8):\n");
	exact=0;
	WinAt("freestyle","c8 d8 e8 g8 h8","f8",1);
	exact=1;
	WinAt("exactly five","c8 d8 e8 g8 h8","f8",0);
	WinAt("exactly five, just five: c8 d8 e8 g8","c8 d8 e8 g8","f8",1);
	ClearBoard();
	Put("c8 d8 e8 g8 h8",1);
	Expect("exactly five, an overline found through f8",Overline(Pt("f8"),1),1);
	exact=0;

	printf("The computer (Medium):\n");
	// both sides have a four: White, to move, wins rather than blocks
	ClearBoard();
	Put("h8 i8 j8 k8 h10",1);
	Put("d3 d4 d5 d6 g8",-1);
	int p=Move(-1,1);
	printf("  White to move, both sides have a four: plays ");
	PrintPt(p);
	printf("\n");
	Expect("  it is White's five",Five(p,-1),1);
	// Black has a four, White must block it
	ClearBoard();
	Put("h8 i8 j8 k8 f5",1);
	Put("g8 c3 m12 n12",-1);
	p=Move(-1,1);
	printf("  Black's four h8-k8 (g8 white), White plays ");
	PrintPt(p);
	printf("\n");
	Expect("  it blocks at l8",p,Pt("l8"));
	// Black has an open three, White must stop it becoming an open four
	ClearBoard();
	Put("g7 h7 i7 c12",1);
	Put("m3 b14",-1);
	p=Move(-1,1);
	printf("  Black's open three g7 h7 i7, White plays ");
	PrintPt(p);
	printf("\n");
	Place(p,-1);
	Expect("  Black can then make two fours at once",BlackCanFourFour(),0);
	// a broken three counts too
	ClearBoard();
	Put("f7 g7 i7 c12",1);
	Put("m3 b14",-1);
	p=Move(-1,1);
	printf("  Black's broken three f7 g7 _ i7, White plays ");
	PrintPt(p);
	printf("\n");
	Place(p,-1);
	Expect("  Black can then make two fours at once",BlackCanFourFour(),0);

	printf("A game, Black Medium against White Easy, random seed fixed:\n ");
	ClearBoard();
	seed=99;
	int won=0;
	for(int m=0;m<NN;m++)
	{
		level=1;
		if(side<0)level=0;
		p=Think();
		if(p<0)break;
		printf(" ");
		PrintPt(p);
		won=Five(p,side);
		Place(p,side);
		if(won!=0)break;
		side=-side;
	}
	if(won!=0)
	{
		if(side>0)printf("\n  Black wins");
		else printf("\n  White wins");
		printf(" after %d stones: ",stones);
		PrintPt(fiveA);
		printf(" to ");
		PrintPt(fiveB);
		printf("\n");
	}
	else printf("\n  a draw\n");

	if(bad==0)printf("all as expected\n");
	else printf("%d WRONG\n",bad);
	return 0;
}
