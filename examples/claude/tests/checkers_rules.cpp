// The rules of claude/checkers (checkers.h) without a window: move counts
// from the start (perft) and positions for the rules that differ between
// Eastern European and English checkers. The VM, Node and the page print the
// same.
//   Scinc checkers_rules.cpp
#include <stdio.h>
#include "../checkers/checkers.h"

void Clear()
{
	for(int i=0;i<64;i++)bd[i]=0;
}

// a square from its name: "c3" -> index
int Sq(char* s)
{
	int c=s[0]-'a';
	int r=7-(s[1]-'1');
	return r*8+c;
}

void PrintSq(int sq)
{
	printf("%c%d",'a'+(sq&7),8-(sq>>3));
}

void PrintMoves(int s)
{
	int n=GenMoves(s,0);
	printf("  %d move(s):",n);
	for(int i=0;i<n;i++)
	{
		printf(" ");
		int pn=mPathN[i];
		for(int j=0;j<pn;j++)
		{
			if(j>0)
			{
				if(mCapN[i]>0)printf(":");
				else printf("-");
			}
			PrintSq(mPath[i*MAXP+j]);
		}
		if(IsKing(mFinal[i])!=0&&IsKing(mOrig[i])==0)printf("(K)");
	}
	printf("\n");
}

int Perft(int s, int depth, int ply)
{
	int n=GenMoves(s,ply);
	if(depth<=1)return n;
	int sum=0;
	for(int i=0;i<n;i++)
	{
		int k=ply*MAXM+i;
		Make(k);
		sum+=Perft(-s,depth-1,ply+1);
		Unmake(k);
	}
	return sum;
}

void Start()
{
	Clear();
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)
		{
			if(((r+c)&1)==0)continue;
			if(r<3)bd[r*8+c]=-1;
			if(r>4)bd[r*8+c]=1;
		}
	}
}

int main()
{
	InitRules();
	int en[7];
	en[0]=7;en[1]=49;en[2]=302;en[3]=1469;en[4]=7361;en[5]=36768;en[6]=179740;

	printf("English perft from the start (Black moves first; the board is symmetric):\n");
	rules=EN;
	Start();
	for(int d=1;d<=7;d++)
	{
		int p=Perft(-1,d,0);
		char* ok="ok";
		if(p!=en[d-1])ok="WRONG";
		printf("  depth %d: %d (published %d) %s\n",d,p,en[d-1],ok);
	}

	printf("Eastern European perft from the start (White moves first):\n");
	rules=EE;
	Start();
	for(int d=1;d<=7;d++)printf("  depth %d: %d\n",d,Perft(1,d,0));

	printf("A man reaches the last row while capturing (white f6, black e7 b6):\n");
	for(int ee=0;ee<2;ee++)
	{
		rules=EN;
		if(ee==0)rules=EE;
		Clear();
		bd[Sq("f6")]=1;
		bd[Sq("e7")]=-1;
		bd[Sq("b6")]=-1;
		if(rules==EE)printf(" Eastern European, goes on as a king:");
		else printf(" English, stops there:");
		PrintMoves(1);
	}

	printf("Men capture backwards only in Eastern European rules (white d4, black c5 e3):\n");
	for(int ee=0;ee<2;ee++)
	{
		rules=EN;
		if(ee==0)rules=EE;
		Clear();
		bd[Sq("d4")]=1;
		bd[Sq("c5")]=-1;
		bd[Sq("e3")]=-1;
		if(rules==EE)printf(" Eastern European:");
		else printf(" English:");
		PrintMoves(1);
	}

	printf("Kings (white king a1, black c3 f4):\n");
	for(int ee=0;ee<2;ee++)
	{
		rules=EN;
		if(ee==0)rules=EE;
		Clear();
		bd[Sq("a1")]=2;
		bd[Sq("c3")]=-1;
		bd[Sq("f4")]=-1;
		if(rules==EE)printf(" Eastern European, lands only on e5, where it can capture again:");
		else printf(" English, no piece next to it:");
		PrintMoves(1);
	}

	printf("A captured piece stays until the move ends and can't be jumped twice\n");
	printf("(Eastern European, white king h2, black g3 e5 c5 c3 e3; the square is closed):\n");
	rules=EE;
	Clear();
	bd[Sq("h2")]=2;
	bd[Sq("g3")]=-1;
	bd[Sq("e5")]=-1;
	bd[Sq("c5")]=-1;
	bd[Sq("c3")]=-1;
	bd[Sq("e3")]=-1;
	PrintMoves(1);

	printf("Quiet moves when there is nothing to capture (English, white king d4):\n");
	rules=EN;
	Clear();
	bd[Sq("d4")]=2;
	PrintMoves(1);
	printf(" Eastern European, the king flies:\n");
	rules=EE;
	PrintMoves(1);

	printf("The computer, Medium, from the start, Eastern European:\n");
	rules=EE;
	Start();
	side=1;
	level=1;
	seed=1234567;
	int k=Think();
	printf("  depth %d, plays ",thinkDepth);
	PrintSq(mFrom[k]);
	printf("-");
	PrintSq(mTo[k]);
	printf("\n");

	printf("Giveaway: White man e3, black man c5, White to move (Eastern European):\n");
	for(int gv=0;gv<2;gv++)
	{
		giveaway=gv;
		Clear();
		bd[Sq("e3")]=1;
		bd[Sq("c5")]=-1;
		side=1;
		seed=1234567;
		k=Think();
		if(gv!=0)printf(" giveaway, gives the man away (c5 must take it): ");
		else printf(" normal, keeps away from c5: ");
		PrintSq(mFrom[k]);
		printf("-");
		PrintSq(mTo[k]);
		if(thinkScore>=WIN-200)printf(", a forced win");
		printf("\n");
	}
	printf("Giveaway: White man h4 blocked by black g5 f6, White to move:\n");
	Clear();
	bd[Sq("h4")]=1;
	bd[Sq("g5")]=-1;
	bd[Sq("f6")]=-1;
	for(int gv=0;gv<2;gv++)
	{
		giveaway=gv;
		int v=Search(1,2,1,-INF,INF);
		if(gv!=0)printf(" giveaway: White has %d moves, score %d (a win)\n",GenMoves(1,0),v);
		else printf(" normal: White has %d moves, score %d (a loss)\n",GenMoves(1,0),v);
	}
	giveaway=0;
	return 0;
}
