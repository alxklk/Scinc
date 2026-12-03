// reversi.h: the rules (legal moves, flips, passes, the end of the game)
// and the computer player (alpha-beta search) of reversi.cpp, without any
// drawing, so tests can use them too (claude/tests/reversi_rules.cpp).
// Call InitReversi() once first, then SetStart().
#ifndef REVERSI_H
#define REVERSI_H

// ---------------------------------------------------------------- board

// A 10x10 board with a wall around the 8x8 playing area: square
// (r+1)*10+(c+1), r=0 the top row (row 1), c=0 the a column. A step in any of
// the 8 directions from a playing square lands on the board or on the wall.
// +1 black, -1 white, 0 empty, WALL around.
#define WALL 9
#define PASS 0
int b[100];
int side=1;          // to move: 1 black, -1 white; Black moves first
int empties=60;

int DIRS[8];
int SQS[64];         // the playing squares, by importance: corners first
int W[100];          // square weights for the evaluation

int Sq(int r, int c)
{
	return (r+1)*10+c+1;
}
int RowOf(int sq)
{
	return sq/10-1;
}
int ColOf(int sq)
{
	return sq%10-1;
}

// ---------------------------------------------------------------- moves

// Move lists, one per search ply, one for the UI and one for the
// evaluation's mobility count: move i of list ply is mv[ply*MAXM+i].
#define MAXM 40
#define MAXPLY 64
#define UIPLY 64
#define EVPLY 65
#define NPLY 66
#define NMV 2640       // NPLY*MAXM
int mvN[NPLY];
int mv[NMV];

// the moves made so far, game and search together, and the discs each one
// turned over (to take them back)
#define MAXSTK 200
int sp=0;
int uSq[MAXSTK];
int uFl[MAXSTK];     // where its flips start in flS
#define MAXFL 4000
int flS[MAXFL];
int flTop=0;

void InitReversi()
{
	DIRS[0]=-11;DIRS[1]=-10;DIRS[2]=-9;DIRS[3]=-1;
	DIRS[4]=1;DIRS[5]=9;DIRS[6]=10;DIRS[7]=11;
	// the classic weights: corners are worth most; the squares next to a
	// corner give it away; edges are good, the rest roughly even
	int w[64];
	w[0]=100;w[1]=-20;w[2]=10;w[3]=5;
	w[8]=-20;w[9]=-50;w[10]=-2;w[11]=-2;
	w[16]=10;w[17]=-2;w[18]=1;w[19]=0;
	w[24]=5;w[25]=-2;w[26]=0;w[27]=0;
	for(int r=0;r<4;r++)
	{
		for(int c=0;c<4;c++)
		{
			int v=w[r*8+c];
			if(c>r)v=w[r*8+c];
			else v=w[c*8+r];
			w[r*8+c]=v;
			w[r*8+7-c]=v;
			w[(7-r)*8+c]=v;
			w[(7-r)*8+7-c]=v;
		}
	}
	for(int i=0;i<100;i++)
	{
		W[i]=0;
		b[i]=WALL;
	}
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)W[Sq(r,c)]=w[r*8+c];
	}
	// the squares sorted by weight, best first: the order moves are tried
	int n=0;
	for(int v=100;v>=-50;v--)
	{
		for(int r=0;r<8;r++)
		{
			for(int c=0;c<8;c++)
			{
				if(w[r*8+c]==v)
				{
					SQS[n]=Sq(r,c);
					n++;
				}
			}
		}
	}
	for(int i=0;i<NPLY;i++)mvN[i]=0;
	sp=0;
	flTop=0;
}

void SetStart()
{
	for(int r=0;r<8;r++)
	{
		for(int c=0;c<8;c++)b[Sq(r,c)]=0;
	}
	b[Sq(3,3)]=-1;
	b[Sq(4,4)]=-1;
	b[Sq(3,4)]=1;
	b[Sq(4,3)]=1;
	side=1;
	empties=60;
	sp=0;
	flTop=0;
}

// a position from 64 characters, row 1 first: 'X' or 'B' black, 'O' or 'W'
// white, anything else empty; then s: who moves
void SetBoard(char* t, int s)
{
	empties=0;
	for(int i=0;i<64;i++)
	{
		int ch=t[i];
		int v=0;
		if(ch=='X'||ch=='B')v=1;
		if(ch=='O'||ch=='W')v=-1;
		if(v==0)empties++;
		b[Sq(i/8,i%8)]=v;
	}
	side=s;
	sp=0;
	flTop=0;
}

// may side s put a disc on sq?
int Legal(int sq, int s)
{
	if(b[sq]!=0)return 0;
	for(int i=0;i<8;i++)
	{
		int d=DIRS[i];
		int t=sq+d;
		if(b[t]!=-s)continue;
		t+=d;
		while(b[t]==-s)t+=d;
		if(b[t]==s)return 1;
	}
	return 0;
}

// the legal moves of side s into list ply, corners first; their number
int Gen(int s, int ply)
{
	int n=0;
	int base=ply*MAXM;
	for(int i=0;i<64;i++)
	{
		int sq=SQS[i];
		if(Legal(sq,s)!=0)
		{
			mv[base+n]=sq;
			n++;
		}
	}
	mvN[ply]=n;
	return n;
}

int Count(int s)
{
	int n=0;
	for(int i=0;i<64;i++)
	{
		if(b[SQS[i]]==s)n++;
	}
	return n;
}

// the side to move puts a disc on sq (or passes: PASS)
void Make(int sq)
{
	uSq[sp]=sq;
	uFl[sp]=flTop;
	sp++;
	if(sq!=PASS)
	{
		b[sq]=side;
		empties--;
		for(int i=0;i<8;i++)
		{
			int d=DIRS[i];
			int t=sq+d;
			if(b[t]!=-side)continue;
			t+=d;
			while(b[t]==-side)t+=d;
			if(b[t]!=side)continue;
			t=sq+d;
			while(b[t]==-side)
			{
				b[t]=side;
				flS[flTop]=t;
				flTop++;
				t+=d;
			}
		}
	}
	side=-side;
}

void Unmake()
{
	sp--;
	side=-side;
	int sq=uSq[sp];
	if(sq==PASS)return;
	while(flTop>uFl[sp])
	{
		flTop--;
		b[flS[flTop]]=-side;
	}
	b[sq]=0;
	empties++;
}

// the number of discs the last move turned over, and which (i-th)
int Flipped()
{
	return flTop-uFl[sp-1];
}
int FlippedSq(int i)
{
	return flS[uFl[sp-1]+i];
}

// ---------------------------------------------------------------- search

#define WIN 100000
#define INF 1000000

int seed=1234567;
int rnd(int n)
{
	seed=(seed*1103515245+12345)&0x7fffffff;
	return ((seed>>8)&0x7fffff)%n;
}

int level=1;           // 0 easy, 1 medium, 2 hard
int nodes=0;
int abortS=0;
float tStart=0;
float tLimit=3;
int noClock=0;         // tests: depth limits only, so every machine plays alike

// the game is over: a win (by the disc difference) or a loss, for the side
// to move
int Final()
{
	int d=Count(side)-Count(-side);
	if(d>0)return WIN+d;
	if(d<0)return -WIN+d;
	return 0;
}

int CornerOf(int i)
{
	if(i==0)return Sq(0,0);
	if(i==1)return Sq(0,7);
	if(i==2)return Sq(7,0);
	return Sq(7,7);
}

// For the side to move: the squares held (by weight; once a corner is
// taken, the squares next to it are no longer a danger), the moves each
// side has (mobility), and towards the end, the discs themselves.
int Eval()
{
	if(empties==0)return Final();
	int s=0;
	for(int i=0;i<64;i++)
	{
		int sq=SQS[i];
		int p=b[sq];
		if(p!=0)s+=W[sq]*p;
	}
	for(int i=0;i<4;i++)
	{
		int cs=CornerOf(i);
		if(b[cs]==0)continue;
		// the weights of the three squares next to a taken corner become
		// small and positive
		int dr=1;
		if(RowOf(cs)==7)dr=-1;
		int dc=1;
		if(ColOf(cs)==7)dc=-1;
		int a1=cs+dc;
		int a2=cs+dr*10;
		int a3=cs+dr*10+dc;
		s+=(5-W[a1])*b[a1]+(5-W[a2])*b[a2]+(5-W[a3])*b[a3];
	}
	s=s*side;
	int m1=Gen(side,EVPLY);
	int m2=Gen(-side,EVPLY);
	if(m1==0&&m2==0)return Final();
	s+=(m1-m2)*8;
	if(empties<16)s+=(Count(side)-Count(-side))*(16-empties)/2;
	return s;
}

void Tick()
{
	nodes++;
	if((nodes&255)==0)
	{
		if(noClock==0&&Time()-tStart>tLimit)abortS=1;
#ifdef WS_H
		Poll();    // keeps the window alive while the computer thinks
#endif
	}
}

// passed: the move before was a pass (if this side can't move either, the
// game is over). exact: search to the end of the game, scoring the discs.
int exact=0;

int Search(int depth, int ply, int alpha, int beta, int passed)
{
	Tick();
	if(abortS!=0)return 0;
	if(empties==0)return Final();
	if(depth<=0&&exact==0)return Eval();
	if(ply>=MAXPLY-1)return Eval();
	int n=Gen(side,ply);
	if(n==0)
	{
		if(passed!=0)return Final();
		Make(PASS);
		int v=-Search(depth,ply+1,-beta,-alpha,1);
		Unmake();
		return v;
	}
	int best=-INF;
	for(int i=0;i<n;i++)
	{
		Make(mv[ply*MAXM+i]);
		int v=-Search(depth-1,ply+1,-beta,-alpha,0);
		Unmake();
		if(abortS!=0)return 0;
		if(v>best)
		{
			best=v;
			if(v>alpha)
			{
				alpha=v;
				if(alpha>=beta)break;
			}
		}
	}
	return best;
}

int thinkDepth=0;      // the depth the last search finished (99: to the end)
int thinkScore=0;      // its score, without the noise

// one search of every root move at depth (exact: to the end); bestOut:
// the index into ord; returns 0 if the time ran out
int ord[MAXM];
int bestOut=0;
int scoreOut=0;

int RootSearch(int n, int depth, int noise)
{
	int alpha=-INF;
	int bestThis=-1;
	int bestV=-INF;
	int bestRaw=-INF;
	for(int j=0;j<n;j++)
	{
		Make(ord[j]);
		int a=alpha;
		if(noise>0)a=-INF;   // the noisy pick needs every score
		int v=-Search(depth-1,1,-INF,-a,0);
		Unmake();
		if(abortS!=0)return 0;
		int raw=v;
		if(noise>0)v+=rnd(noise*2+1)-noise;
		if(v>bestV)
		{
			bestV=v;
			bestRaw=raw;
			bestThis=j;
			if(v>alpha)alpha=v;
		}
	}
	bestOut=bestThis;
	scoreOut=bestRaw;
	return 1;
}

// Picks the computer's move: a square, or PASS when it has none.
int Think()
{
	int n=Gen(side,0);
	thinkDepth=0;
	thinkScore=0;
	if(n==0)return PASS;
	for(int i=0;i<n;i++)ord[i]=mv[i];
	if(n==1)return ord[0];
	int maxD=2;
	int noise=40;
	int solve=0;           // empties left when the game is searched to its end
	tLimit=8;
	if(level==1)
	{
		maxD=5;
		noise=6;
		tLimit=1.5;
	}
	if(level==2)
	{
		maxD=40;
		noise=0;
		tLimit=3;
		solve=12;
	}
	// near the end: a shallow search to order the moves, then the rest of
	// the game searched to its end
	if(solve>0&&empties<=solve)maxD=4;
	tStart=Time();
	abortS=0;
	nodes=0;
	exact=0;
	int best=ord[0];
	for(int depth=1;depth<=maxD;depth++)
	{
		if(depth>empties)break;
		if(RootSearch(n,depth,noise)==0)break;
		best=ord[bestOut];
		thinkScore=scoreOut;
		thinkDepth=depth;
		// the best move goes first in the next iteration
		for(int j=bestOut;j>0;j--)ord[j]=ord[j-1];
		ord[0]=best;
		if(scoreOut>=WIN||scoreOut<=-WIN)break;   // the end is in sight
		if(noClock==0)
		{
			if(Time()-tStart>tLimit*0.3)break;    // the next depth won't finish
			if(level==1&&Time()-tStart>0.25)break;
		}
	}
	if(solve>0&&empties<=solve)
	{
		// the rest of the game, to the end, if the time allows
		exact=1;
		if(RootSearch(n,60,0)!=0)
		{
			best=ord[bestOut];
			thinkScore=scoreOut;
			thinkDepth=99;
		}
		exact=0;
	}
	return best;
}

#endif
