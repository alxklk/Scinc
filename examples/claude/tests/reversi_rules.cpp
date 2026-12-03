// The rules of claude/reversi (reversi.h) without a window: move counts
// from the start (perft) compared with the published ones, flips in several
// directions, a forced pass, the end of a game, and the computer: taking a
// corner, and Hard's exact endgame checked against a plain full search.
// The VM, Node and the page print the same.
//   Scinc reversi_rules.cpp
#include <stdio.h>
#include "../reversi/reversi.h"

// counting a pass as a move, and a finished game as one sequence
int Perft(int depth, int ply, int passed)
{
	int n=Gen(side,ply);
	if(n==0)
	{
		if(passed!=0)return 1;
		Make(PASS);
		int v=1;
		if(depth>1)v=Perft(depth-1,ply+1,1);
		Unmake();
		return v;
	}
	if(depth<=1)return n;
	int sum=0;
	for(int i=0;i<n;i++)
	{
		Make(mv[ply*MAXM+i]);
		sum+=Perft(depth-1,ply+1,0);
		Unmake();
	}
	return sum;
}

int bad=0;

void PrintSq(int sq)
{
	if(sq==PASS)printf("pass");
	else printf("%c%d",'a'+ColOf(sq),RowOf(sq)+1);
}

void PrintMoves(int s)
{
	int n=Gen(s,UIPLY);
	printf(" %d:",n);
	for(int i=0;i<n;i++)
	{
		printf(" ");
		PrintSq(mv[UIPLY*MAXM+i]);
	}
	printf("\n");
}

void Expect(int got, int want)
{
	if(got!=want)
	{
		printf("  WRONG (expected %d)\n",want);
		bad++;
	}
}

// the disc difference at the end with best play by both, by a full search
// with no pruning, for the side to move
int Plain(int passed)
{
	int n=0;
	int list[MAXM];
	for(int i=0;i<64;i++)
	{
		int sq=SQS[i];
		if(Legal(sq,side)!=0)
		{
			list[n]=sq;
			n++;
		}
	}
	if(n==0)
	{
		if(passed!=0)return Count(side)-Count(-side);
		Make(PASS);
		int v=-Plain(1);
		Unmake();
		return v;
	}
	int best=-1000;
	for(int i=0;i<n;i++)
	{
		Make(list[i]);
		int v=-Plain(0);
		Unmake();
		if(v>best)best=v;
	}
	return best;
}

int main()
{
	InitReversi();
	noClock=1;     // the same moves on any machine

	printf("Perft from the start (a pass counts as a move):\n");
	int pub[8];
	pub[0]=4;pub[1]=12;pub[2]=56;pub[3]=244;pub[4]=1396;pub[5]=8200;pub[6]=55092;pub[7]=390216;
	for(int d=1;d<=8;d++)
	{
		SetStart();
		int p=Perft(d,0,0);
		char* ok="ok";
		if(p!=pub[d-1])
		{
			ok="WRONG";
			bad++;
		}
		printf("  depth %d: %d (published %d) %s\n",d,p,pub[d-1],ok);
	}

	printf("Black's first moves (the four are alike by symmetry):");
	SetStart();
	PrintMoves(1);

	printf("Flips in three directions at once: Black plays d4 with white e4 f4\n");
	printf("(black g4 behind), white d5 (black d6 behind), white c3 (black b2\n");
	printf("behind), and white c4 with nothing behind it:\n");
	SetBoard("........"
	         ".X......"
	         "..O....."
	         "..O.OOX."
	         "...O...."
	         "...X...."
	         "........"
	         "........",1);
	Make(Sq(3,3));
	printf("  turned over:");
	int nf=Flipped();
	for(int i=0;i<nf;i++)
	{
		printf(" ");
		PrintSq(FlippedSq(i));
	}
	printf(" (%d), c4 stays white: %d\n",nf,b[Sq(3,2)]==-1);
	Expect(nf,4);
	Unmake();
	printf("  taken back: d4 empty %d, e4 white %d\n",b[Sq(3,3)]==0,b[Sq(3,4)]==-1);

	printf("A forced pass: black a1, white b1, the rest empty, White to move:\n");
	SetBoard("XO......"
	         "........"
	         "........"
	         "........"
	         "........"
	         "........"
	         "........"
	         "........",-1);
	printf("  White");
	PrintMoves(-1);
	printf("  Black");
	PrintMoves(1);
	printf("The end: one black disc and nothing else, so neither side can move:\n");
	SetBoard("X......."
	         "........"
	         "........"
	         "........"
	         "........"
	         "........"
	         "........"
	         "........",-1);
	printf("  White %d moves, Black %d moves, White to move scores %d (a loss by 1)\n",
		Gen(-1,0),Gen(1,1),Search(3,0,-INF,INF,0));

	printf("The computer, its random seed fixed:\n");
	printf(" The corner a1 (black c3 behind white b2): one move ahead, the\n");
	printf(" evaluation scores each of Black's moves, the corner highest:\n ");
	SetBoard("........"
	         ".O......"
	         "..XO...."
	         "...OX..."
	         "...XO..."
	         "........"
	         "........"
	         "........",1);
	int n=Gen(1,0);
	int bestSq=0;
	int bestV=-INF;
	for(int i=0;i<n;i++)
	{
		int sq=mv[i];
		Make(sq);
		int v=-Eval();
		Unmake();
		printf(" ");
		PrintSq(sq);
		printf(" %d",v);
		if(v>bestV)
		{
			bestV=v;
			bestSq=sq;
		}
	}
	printf("\n");
	Expect(bestSq,Sq(0,0));
	level=1;
	seed=1234567;
	int m=Think();
	printf(" Medium, 5 moves ahead, sees that White can't take the corner from\n");
	printf(" it and plays ");
	PrintSq(m);
	printf(" first\n");

	printf(" Medium against itself from the start, to 8 empty squares:\n ");
	SetStart();
	seed=1234567;
	while(empties>8)
	{
		if(Gen(side,UIPLY)==0)
		{
			printf(" pass");
			Make(PASS);
			continue;
		}
		m=Think();
		printf(" ");
		PrintSq(m);
		Make(m);
	}
	printf("\n");
	int s0=side;
	int full=Plain(0);
	level=2;
	m=Think();
	printf(" then Hard, searching to the end, plays ");
	PrintSq(m);
	int hd=thinkScore;
	if(hd>=WIN)hd-=WIN;
	else if(hd<=-WIN)hd+=WIN;
	printf(" for a final difference of %d; a full search without pruning\n",hd);
	if(s0>0)printf("  says %d (for Black, to move)\n",full);
	else printf("  says %d (for White, to move)\n",full);
	Expect(hd,full);

	if(bad==0)printf("all as expected\n");
	else printf("%d WRONG\n",bad);
	return 0;
}
