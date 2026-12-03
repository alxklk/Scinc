// The rules of claude/chess (chess.h) without a window: move counts (perft)
// compared with the published ones, move names, check, mate, stalemate, the
// draws, and the computer finding mates. The VM and Node print the same.
//   Scinc chess_rules.cpp
#include <stdio.h>
#include "../chess/chess.h"

int Perft(int depth, int ply)
{
	int n=Gen(side,ply,0);
	int sum=0;
	for(int i=0;i<n;i++)
	{
		Make(mv[ply*MAXM+i]);
		if(InCheck(-side)==0)
		{
			if(depth<=1)sum++;
			else sum+=Perft(depth-1,ply+1);
		}
		Unmake();
	}
	return sum;
}

int bad=0;

void PerftLine(char* name, char* fen, int d, int want)
{
	SetFen(fen);
	int p=Perft(d,0);
	char* ok="ok";
	if(p!=want)
	{
		ok="WRONG";
		bad++;
	}
	printf("  %s depth %d: %d (published %d) %s\n",name,d,p,want,ok);
}

// every legal move, by name
void Moves(char* fen)
{
	SetFen(fen);
	int n=GenLegal(UIPLY);
	char s[16];
	printf("  %d:",n);
	for(int i=0;i<n;i++)
	{
		San(mv[UIPLY*MAXM+i],s);
		printf(" %s",s);
	}
	printf("\n");
}

// does s contain pat?
int Contains(char* s, char* pat)
{
	for(int i=0;s[i]!=0;i++)
	{
		int j=0;
		while(pat[j]!=0&&s[i+j]==pat[j])j++;
		if(pat[j]==0)return 1;
	}
	return 0;
}

// the legal moves whose names contain pat
void MovesWith(char* fen, char* pat)
{
	SetFen(fen);
	int n=GenLegal(UIPLY);
	char s[16];
	int k=0;
	for(int i=0;i<n;i++)
	{
		San(mv[UIPLY*MAXM+i],s);
		if(Contains(s,pat)!=0)
		{
			printf(" %s",s);
			k++;
		}
	}
	printf(" (%d of %d moves)\n",k,n);
}

void State(char* what)
{
	int n=GenLegal(UIPLY);
	printf("  %s: %d moves, in check %d",what,n,InCheck(side));
	if(n==0&&InCheck(side)!=0)printf(", checkmate");
	if(n==0&&InCheck(side)==0)printf(", stalemate");
	printf("\n");
}

// plays legal move by its name
void PlaySan(char* want)
{
	int n=GenLegal(UIPLY);
	char s[16];
	for(int i=0;i<n;i++)
	{
		int m=mv[UIPLY*MAXM+i];
		San(m,s);
		int eq=1;
		for(int j=0;j<16;j++)
		{
			if(s[j]!=want[j])
			{
				eq=0;
				break;
			}
			if(s[j]==0)break;
		}
		if(eq!=0)
		{
			Make(m);
			return;
		}
	}
	printf("  no move %s!\n",want);
	bad++;
}

void Best(char* what, char* fen, int lv)
{
	SetFen(fen);
	ClearTT();
	level=lv;
	seed=1234567;
	int m=Think();
	char s[16];
	San(m,s);
	printf("  %s: %s",what,s);
	if(thinkScore>=MATE-500)printf(", mate in %d",(MATE-thinkScore+1)/2);
	printf("\n");
}

// the computer plays both sides from fen until the game ends
void SelfPlay(char* fen, int lv, int maxPly)
{
	SetFen(fen);
	ClearTT();
	level=lv;
	seed=1234567;
	char s[16];
	printf(" ");
	for(int p=0;p<maxPly;p++)
	{
		int n=GenLegal(UIPLY);
		if(n==0)
		{
			if(InCheck(side)!=0)printf(" (checkmate)\n");
			else printf(" (stalemate)\n");
			return;
		}
		if(RepCount()>=2||half>=100||Insufficient()!=0)
		{
			printf(" (draw)\n");
			return;
		}
		int m=Think();
		San(m,s);
		if(side>0)printf(" %d.",fullmove);
		else if(p==0)printf(" %d...",fullmove);
		printf(" %s",s);
		Make(m);
	}
	printf(" (stopped)\n");
}

int main()
{
	InitChess();

	printf("Perft (published counts from the Chess Programming Wiki):\n");
	PerftLine("start",START,1,20);
	PerftLine("start",START,2,400);
	PerftLine("start",START,3,8902);
	PerftLine("start",START,4,197281);
	char* kiwi="r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
	PerftLine("kiwipete",kiwi,1,48);
	PerftLine("kiwipete",kiwi,2,2039);
	PerftLine("kiwipete",kiwi,3,97862);
	char* p3="8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
	PerftLine("position 3",p3,1,14);
	PerftLine("position 3",p3,2,191);
	PerftLine("position 3",p3,3,2812);
	PerftLine("position 3",p3,4,43238);
	char* p4="r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
	PerftLine("position 4",p4,1,6);
	PerftLine("position 4",p4,2,264);
	PerftLine("position 4",p4,3,9467);
	char* p5="rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
	PerftLine("position 5",p5,1,44);
	PerftLine("position 5",p5,2,1486);
	PerftLine("position 5",p5,3,62379);

	printf("Move names:\n");
	printf(" two rooks can reach the d file, named by file (Rad1, Rhd1):\n");
	MovesWith("4k3/8/8/8/8/8/1K6/R6R w - - 0 1","d1");
	printf(" two rooks on the a file, named by rank (R1a3, R5a3):\n");
	MovesWith("7k/8/8/R7/8/8/7K/R7 w - - 0 1","a3");
	printf(" three queens reach b2 (Qa1b2 needs file and rank, Q3b2 the rank, Qcb2 the file):\n");
	MovesWith("8/7k/8/8/8/Q7/8/Q1Q3K1 w - - 0 1","b2");
	printf(" en passant, written as a pawn capture (exd6):\n");
	MovesWith("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1","x");
	printf(" promotion to any of four pieces, check marked (+):\n");
	Moves("k7/4P3/8/8/8/8/8/4K3 w - - 0 1");

	printf("Castling:\n");
	printf(" both ways:");
	MovesWith("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1","O");
	printf(" not through an attacked square (rook f8 covers f1):");
	MovesWith("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1","O");
	printf(" not out of check (rook e8):");
	MovesWith("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1","O");
	printf(" b1 may be attacked, only c1 and d1 matter (rook b8):");
	MovesWith("1r2k3/8/8/8/8/8/8/R3K3 w Q - 0 1","O");
	printf(" the right is lost once the rook has moved: Rh2 Kd7 Rh1 Ke8, then:");
	SetFen("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1");
	PlaySan("Rh2");
	PlaySan("Kd7");
	PlaySan("Rh1");
	PlaySan("Ke8");
	{
		int n=GenLegal(UIPLY);
		char s[16];
		for(int i=0;i<n;i++)
		{
			San(mv[UIPLY*MAXM+i],s);
			if(s[0]=='O')printf(" %s",s);
		}
		printf("\n");
	}

	printf("The end of a game:\n");
	SetFen(START);
	PlaySan("f3");
	PlaySan("e5");
	PlaySan("g4");
	printf("  1. f3 e5 2. g4, Black's mating move is named Qh4#:");
	MovesWith("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2","#");
	SetFen("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2");
	PlaySan("Qh4#");
	State("after Qh4#, White");
	SetFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
	State("king h8 against queen f7 and king g6, Black");
	printf(" draws by too little material:");
	SetFen("8/8/4k3/8/8/2N5/8/4K3 w - - 0 1");
	printf(" knight %d,",Insufficient());
	SetFen("8/2b5/4k3/8/8/2B5/8/4K3 w - - 0 1");
	printf(" bishops on one colour %d,",Insufficient());
	SetFen("8/3b4/4k3/8/8/2B5/8/4K3 w - - 0 1");
	printf(" on both colours %d,",Insufficient());
	SetFen("8/8/4k3/8/8/2N5/2N5/4K3 w - - 0 1");
	printf(" two knights %d,",Insufficient());
	SetFen("8/8/4k3/8/8/8/P7/4K3 w - - 0 1");
	printf(" a pawn %d\n",Insufficient());
	printf(" repetition: Nf3 Nf6 Ng1 Ng8 twice, the start position seen before:");
	SetFen(START);
	for(int k=0;k<2;k++)
	{
		PlaySan("Nf3");
		PlaySan("Nf6");
		PlaySan("Ng1");
		PlaySan("Ng8");
		printf(" %d",RepCount());
	}
	printf(" times (2: the third time, a draw)\n");

	printf("The computer, its random seed fixed:\n");
	Best("Medium, from the start",START,1);
	Best("Medium, the Scholar's mate",
		"r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 0 1",1);
	Best("Medium, Black to move mates in 3",
		"r1b1kb1r/pppp1ppp/5q2/4n3/3KP3/2N3PN/PPP4P/R1BQ1B1R b kq - 0 1",1);
	Best("Medium, takes the hanging queen",
		"rnb1kbnr/pppp1ppp/8/4p1q1/4P3/3P4/PPP2PPP/RNBQKBNR w KQkq - 0 1",1);
	printf(" Medium mates with king and queen against king:\n");
	SelfPlay("8/8/8/4k3/8/8/8/4K2Q w - - 0 1",1,100);
	printf(" and with king and rook:\n");
	SelfPlay("8/8/8/4k3/8/8/8/R3K3 w - - 0 1",1,100);

	if(bad==0)printf("all as expected\n");
	else printf("%d WRONG\n",bad);
	return 0;
}
