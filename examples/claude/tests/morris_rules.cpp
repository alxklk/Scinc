// The rules of claude/morris (morris.h) without a window: move counts from
// the start, mills and what they may remove, flying, the ways to lose, and
// the computer closing and blocking mills. The VM and Node print the same.
//   Scinc morris_rules.cpp
#include <stdio.h>
#include "../morris/morris.h"

int bad=0;

int Perft(int d, int ply)
{
	int n=Gen(ply);
	if(d<=1)return n;
	int s=0;
	for(int i=0;i<n;i++)
	{
		Make(mv[ply*MAXM+i]);
		s+=Perft(d-1,ply+1);
		Unmake();
	}
	return s;
}

void Check(char* what, int got, int want)
{
	char* ok="ok";
	if(got!=want)
	{
		ok="WRONG";
		bad++;
	}
	printf("  %s: %d (expected %d) %s\n",what,got,want,ok);
}

// men of side s on the points named in pts ("a7 d7 g1")
void Put(char* pts, int s)
{
	int i=0;
	while(pts[i]!=0)
	{
		if(pts[i]>='a'&&pts[i]<='g')
		{
			int c=pts[i]-'a';
			int r=pts[i+1]-'1';
			int p=PointAt(c,r);
			if(p<0)printf("  no point %c%c!\n",pts[i],pts[i+1]);
			else
			{
				bd[p]=s;
				men[KI(s)]++;
			}
			i++;
		}
		i++;
	}
}

// a position: white and black men, the men each still has to place, and
// the side to move
void Pos(char* w, char* bl, int hw, int hb, int s)
{
	NewPosition();
	hand[0]=hw;
	hand[1]=hb;
	Put(w,1);
	Put(bl,-1);
	side=s;
	hash=HashAll();
}

void Moves()
{
	int n=Gen(UIPLY);
	char s[16];
	printf("  %d:",n);
	for(int i=0;i<n;i++)
	{
		MoveText(mv[UIPLY*MAXM+i],s);
		printf(" %s",s);
	}
	printf("\n");
}

void Best(char* what)
{
	ClearTT();
	level=1;
	seed=1234567;
	int m=Think();
	char s[16];
	MoveText(m,s);
	printf("  %s: %s\n",what,s);
}

int main()
{
	InitMorris();

	printf("Move counts from the start (no mill can close before the 5th ply,\n");
	printf("so the first four are 24, 24*23, 24*23*22, 24*23*22*21):\n");
	NewPosition();
	Check("depth 1",Perft(1,0),24);
	Check("depth 2",Perft(2,0),552);
	Check("depth 3",Perft(3,0),12144);
	Check("depth 4",Perft(4,0),255024);
	printf("  depth 5: %d (24*23*22*21*20 = 5100480, plus one more for each\n",Perft(5,0));
	printf("  placement that closes a mill: Black then has two men to choose from)\n");

	printf("Closing a mill by placing (white a7 d7, black a1 d1 g1 b6):\n");
	printf(" only b6 may go, a1 d1 g1 are a mill:\n");
	Pos("a7 d7","a1 d1 g1 b6",7,5,1);
	Moves();
	printf(" all black men in mills (a1 d1 g1): any of them may go:\n");
	Pos("a7 d7","a1 d1 g1",7,6,1);
	Moves();

	printf("Moving along the lines (white a7 b6 c5 d6, black elsewhere, nothing to place):\n");
	Pos("a7 b6 c5 d6","g1 f2 e3 d2",0,0,1);
	Moves();
	printf(" closing a mill by moving (white a4 d7 g7 b6: a4-a7 closes a7 d7 g7):\n");
	Pos("a4 d7 g7 b6","g1 f2 e3 d2",0,0,1);
	Moves();

	printf("Flying (white a7 d7 b4, three men, black g1 f2 e3 d2):\n");
	Pos("a7 d7 b4","g1 f2 e3 d2",0,0,1);
	flying=1;
	Check(" with Flying on, any man to any of the 17 free points, g7 closing a\n  mill with one of 4 removals: 3*17-1+4 moves",Gen(UIPLY),54);
	flying=0;
	Check(" with Flying off, only steps (a7: 1, d7: 2, b4: 4)",Gen(UIPLY),7);
	Moves();
	flying=1;

	printf("Losing:\n");
	printf(" white a7 d7 a4, black a1 d1 g4 b6, Black to move:\n");
	Pos("a7 d7 a4","a1 d1 g4 b6",0,0,-1);
	{
		int n=Gen(UIPLY);
		int m=-1;
		for(int i=0;i<n;i++)
		{
			int q=mv[UIPLY*MAXM+i];
			if(From(q)==PointAt(6,3)&&To(q)==PointAt(6,0)&&Rem(q)==PointAt(0,3))m=q;
		}
		char s[16];
		MoveText(m,s);
		printf("  Black plays %s, closing a1 d1 g1\n",s);
		Make(m);
		Check("  White, down to two men, has lost",Lost(),1);
	}
	printf(" White a7 g7 a1 g1 (four men, no flying) shut in by black d7 a4 g4 d1:\n");
	Pos("a7 g7 a1 g1","d7 a4 g4 d1 c5",0,0,1);
	Check("  White's moves",Gen(UIPLY),0);
	Check("  White has lost",Lost(),1);
	tStart=Time();
	tLimit=100;
	abortS=0;
	Check("  the search scores it as lost (-100000)",Search(2,0,-INF,INF),-WIN);
	printf(" with men still to place a side always has a move:\n");
	Pos("a7 g7 a1 g1","d7 a4 g4 d1",1,1,1);
	Check("  White's moves (the 16 free points)",Gen(UIPLY),16);

	printf("The computer at Medium, its random seed fixed:\n");
	Pos("a7 d7","a1 d1",7,7,1);
	Best("both threaten a mill: White closes a7 d7 g7 and takes a man of Black's threat");
	Pos("b6 f4","a1 d1",7,7,1);
	Best("White blocks Black's a1 d1 on g1");
	NewPosition();
	Best("from the start");

	if(bad==0)printf("all as expected\n");
	else printf("%d WRONG\n",bad);
	return 0;
}
