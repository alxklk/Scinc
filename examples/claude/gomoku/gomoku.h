// gomoku.h: the rules (five in a row on a 15x15 board) and the computer
// player of gomoku.cpp, without any drawing, so tests can use them too
// (claude/tests/gomoku_rules.cpp). Call InitGomoku() once first.
#ifndef GOMOKU_H
#define GOMOKU_H

// ---------------------------------------------------------------- board

#define BN 15
#define NN 225         // BN*BN
#define NW 572         // the lines of five cells that fit on the board

// cell r*15+c, r=0 at the top, c=0 the a column. +1 black, -1 white, 0 empty.
int b[NN];
int side=1;            // to move: 1 black (moves first), -1 white
int stones=0;
// Exactly five: a line of six or more (an overline) doesn't win.
// Otherwise (freestyle) five or more in a row wins.
int exact=0;

int DR[4];
int DC[4];

// Every line of five cells (a "window") that fits on the board, with how
// many black and white stones it holds. A window with stones of one colour
// only is a chance for that colour: four of them and the fifth cell makes
// five in a row. The evaluation adds the windows up, and keeps the sum as
// stones come and go.
int wCell[2860];       // NW*5
int cellWin[4500];     // NN*20: the windows through each cell
int cellWinN[NN];
int wB[NW];
int wW[NW];
int wVal[NW];          // the window's worth, from Black's side
int total=0;           // the sum of wVal
int num4B=0;           // windows with four black stones and no white one
int num4W=0;
int nearN[NN];         // stones within two cells: where moves are tried

int V[6];              // a window's worth by its stones of one colour
int A[6];              // a move's worth: making a window of n+1 own stones
int D[6];              // blocking a window of n of the other colour

void ClearBoard()
{
	for(int i=0;i<NN;i++)
	{
		b[i]=0;
		nearN[i]=0;
	}
	for(int w=0;w<NW;w++)
	{
		wB[w]=0;
		wW[w]=0;
		wVal[w]=0;
	}
	total=0;
	num4B=0;
	num4W=0;
	stones=0;
	side=1;
}

void InitGomoku()
{
	DR[0]=0;DC[0]=1;
	DR[1]=1;DC[1]=0;
	DR[2]=1;DC[2]=1;
	DR[3]=1;DC[3]=-1;
	V[0]=0;V[1]=1;V[2]=10;V[3]=100;V[4]=1000;V[5]=100000;
	A[0]=1;A[1]=4;A[2]=30;A[3]=400;A[4]=100000;A[5]=0;
	D[0]=0;D[1]=2;D[2]=20;D[3]=250;D[4]=50000;D[5]=0;
	for(int i=0;i<NN;i++)cellWinN[i]=0;
	int nw=0;
	for(int r=0;r<BN;r++)
	{
		for(int c=0;c<BN;c++)
		{
			for(int d=0;d<4;d++)
			{
				int er=r+4*DR[d];
				int ec=c+4*DC[d];
				if(er<0||er>=BN||ec<0||ec>=BN)continue;
				for(int k=0;k<5;k++)
				{
					int cell=(r+k*DR[d])*BN+c+k*DC[d];
					wCell[nw*5+k]=cell;
					cellWin[cell*20+cellWinN[cell]]=nw;
					cellWinN[cell]++;
				}
				nw++;
			}
		}
	}
	ClearBoard();
}

void WinVal(int w)
{
	int bc=wB[w];
	int wc=wW[w];
	int v=0;
	if(wc==0)v=V[bc];
	else if(bc==0)v=-V[wc];
	wVal[w]=v;
}

void Near(int p, int d)
{
	int r=p/BN;
	int c=p%BN;
	for(int dr=-2;dr<=2;dr++)
	{
		int rr=r+dr;
		if(rr<0||rr>=BN)continue;
		for(int dc=-2;dc<=2;dc++)
		{
			int cc=c+dc;
			if(cc<0||cc>=BN)continue;
			nearN[rr*BN+cc]+=d;
		}
	}
}

void Count4(int w, int d)
{
	if(wB[w]==4&&wW[w]==0)num4B+=d;
	if(wW[w]==4&&wB[w]==0)num4W+=d;
}

// puts a stone of colour s on empty cell p
void Place(int p, int s)
{
	b[p]=s;
	stones++;
	int k0=p*20;
	int n=cellWinN[p];
	for(int i=0;i<n;i++)
	{
		int w=cellWin[k0+i];
		Count4(w,-1);
		total-=wVal[w];
		if(s>0)wB[w]++;
		else wW[w]++;
		WinVal(w);
		total+=wVal[w];
		Count4(w,1);
	}
	Near(p,1);
}

void Remove(int p)
{
	int s=b[p];
	b[p]=0;
	stones--;
	int k0=p*20;
	int n=cellWinN[p];
	for(int i=0;i<n;i++)
	{
		int w=cellWin[k0+i];
		Count4(w,-1);
		total-=wVal[w];
		if(s>0)wB[w]--;
		else wW[w]--;
		WinVal(w);
		total+=wVal[w];
		Count4(w,1);
	}
	Near(p,-1);
}

// the run of colour s through p (counting p as s) in direction d:
// how far it goes each way
int runA=0;
int runB=0;

int Run(int p, int s, int d)
{
	int r=p/BN;
	int c=p%BN;
	runA=0;
	int rr=r+DR[d];
	int cc=c+DC[d];
	while(rr>=0&&rr<BN&&cc>=0&&cc<BN)
	{
		if(b[rr*BN+cc]!=s)break;
		runA++;
		rr+=DR[d];
		cc+=DC[d];
	}
	runB=0;
	rr=r-DR[d];
	cc=c-DC[d];
	while(rr>=0&&rr<BN&&cc>=0&&cc<BN)
	{
		if(b[rr*BN+cc]!=s)break;
		runB++;
		rr-=DR[d];
		cc-=DC[d];
	}
	return 1+runA+runB;
}

// Would a stone of colour s on p make a winning line? The line's ends go
// to fiveA and fiveB (cells).
int fiveA=-1;
int fiveB=-1;

int Five(int p, int s)
{
	for(int d=0;d<4;d++)
	{
		int n=Run(p,s,d);
		int win=0;
		if(n>=5)win=1;
		if(exact!=0&&n!=5)win=0;
		if(win!=0)
		{
			int r=p/BN;
			int c=p%BN;
			fiveA=(r+runA*DR[d])*BN+c+runA*DC[d];
			fiveB=(r-runB*DR[d])*BN+c-runB*DC[d];
			return 1;
		}
	}
	return 0;
}

// a line of six or more through p (for the status line in exact mode)
int Overline(int p, int s)
{
	for(int d=0;d<4;d++)
	{
		if(Run(p,s,d)>=6)return 1;
	}
	return 0;
}

// ---------------------------------------------------------------- moves

// The moves tried at each ply: the empty cells near stones, with a score
// for ordering. List ply holds cMv[ply*NN+i].
#define MAXPLY 24
#define UIPLY 24
#define NPLY 25
#define NCM 5625       // NPLY*NN
int cN[NPLY];
int cMv[NCM];
int cSc[NCM];
int gWin=-1;           // a move that wins at once, or -1
int gBlock=0;          // how many moves the other side would win with

// The moves of colour s into list ply, scored by the windows they make
// (own stones only) and block (the other colour's only). Sets gWin and
// gBlock; a move that blocks a win gets a score above the rest.
int Cands(int s, int ply)
{
	int base=ply*NN;
	int n=0;
	gWin=-1;
	gBlock=0;
	if(stones==0)
	{
		cMv[base]=7*BN+7;
		cSc[base]=0;
		cN[ply]=1;
		return 1;
	}
	for(int p=0;p<NN;p++)
	{
		if(b[p]!=0)continue;
		if(nearN[p]==0)continue;
		int sc=0;
		int k0=p*20;
		int m=cellWinN[p];
		int mayWin=0;
		int mayLose=0;
		for(int i=0;i<m;i++)
		{
			int w=cellWin[k0+i];
			int own=wB[w];
			int opp=wW[w];
			if(s<0)
			{
				own=wW[w];
				opp=wB[w];
			}
			if(opp==0)
			{
				sc+=A[own];
				if(own==4)mayWin=1;
			}
			if(own==0)
			{
				sc+=D[opp];
				if(opp==4)mayLose=1;
			}
		}
		if(mayWin!=0&&gWin<0)
		{
			if(Five(p,s)!=0)gWin=p;
		}
		if(mayLose!=0)
		{
			if(Five(p,-s)!=0)
			{
				gBlock++;
				sc+=10000000;
			}
		}
		cMv[base+n]=p;
		cSc[base+n]=sc;
		n++;
	}
	cN[ply]=n;
	return n;
}

// moves the best remaining move of list ply to position i
void Pick(int ply, int i, int n)
{
	int base=ply*NN;
	int bi=i;
	int bv=cSc[base+i];
	for(int j=i+1;j<n;j++)
	{
		if(cSc[base+j]>bv)
		{
			bv=cSc[base+j];
			bi=j;
		}
	}
	if(bi!=i)
	{
		int t=cMv[base+i];
		cMv[base+i]=cMv[base+bi];
		cMv[base+bi]=t;
		t=cSc[base+i];
		cSc[base+i]=cSc[base+bi];
		cSc[base+bi]=t;
	}
}

// ---------------------------------------------------------------- search

#define WIN 1000000
#define INF 10000000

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
float tLimit=2;
int width=10;          // moves tried at each ply below the root

void Tick()
{
	nodes++;
	if((nodes&63)==0)
	{
		if(Time()-tStart>tLimit)abortS=1;
#ifdef WS_H
		Poll();    // keeps the window alive while the computer thinks
#endif
	}
}

// for colour s to move: a four of its own wins next move; two fours of the
// other side can't both be blocked; otherwise the windows' sum
int Eval(int s, int ply)
{
	int my4=num4B;
	int op4=num4W;
	if(s<0)
	{
		my4=num4W;
		op4=num4B;
	}
	if(my4>0)return WIN-ply-1;
	if(op4>=2)return -(WIN-ply-2);
	return total*s+20;
}

int Search(int s, int depth, int ply, int alpha, int beta)
{
	Tick();
	if(abortS!=0)return 0;
	if(depth<=0||ply>=MAXPLY-1)return Eval(s,ply);
	int n=Cands(s,ply);
	if(n==0)return 0;                 // the board is full
	if(gWin>=0)return WIN-ply;
	int lim=width;
	if(gBlock>0)lim=1;                // only the block (or lose anyway)
	if(lim>n)lim=n;
	int best=-INF;
	for(int i=0;i<lim;i++)
	{
		Pick(ply,i,n);
		int p=cMv[ply*NN+i];
		Place(p,s);
		int v=-Search(-s,depth-1,ply+1,-beta,-alpha);
		Remove(p);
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

int thinkDepth=0;      // the depth the last search finished
int thinkScore=0;      // its score, without Easy's noise

// Picks the computer's move: a cell, or -1 when the board is full.
int Think()
{
	thinkDepth=0;
	thinkScore=0;
	int n=Cands(side,0);
	if(n==0)return -1;
	if(gWin>=0)
	{
		thinkScore=WIN;
		return gWin;
	}
	// the root's moves, best first by their scores
	int rootN=16;
	if(gBlock>0)rootN=1;
	if(rootN>n)rootN=n;
	int ord[16];
	for(int i=0;i<rootN;i++)
	{
		Pick(0,i,n);
		ord[i]=cMv[i];
	}
	if(rootN==1)return ord[0];
	int maxD=2;
	int noise=60;
	width=8;
	tLimit=6;
	if(level==1)
	{
		maxD=4;
		noise=0;
		width=10;
	}
	if(level==2)
	{
		maxD=12;
		noise=0;
		width=12;
		tLimit=2.5;
	}
	tStart=Time();
	abortS=0;
	nodes=0;
	int best=ord[0];
	for(int depth=1;depth<=maxD;depth++)
	{
		int alpha=-INF;
		int bestThis=-1;
		int bestV=-INF;
		int bestRaw=-INF;
		for(int j=0;j<rootN;j++)
		{
			int p=ord[j];
			Place(p,side);
			int a=alpha;
			if(noise>0)a=-INF;   // the noisy pick needs every score
			int v=-Search(-side,depth-1,1,-INF,-a);
			Remove(p);
			if(abortS!=0)break;
			int raw=v;
			if(noise>0&&v>-WIN+100&&v<WIN-100)v+=rnd(noise*2+1)-noise;
			if(v>bestV)
			{
				bestV=v;
				bestRaw=raw;
				bestThis=j;
				if(v>alpha)alpha=v;
			}
		}
		if(bestThis>=0)
		{
			best=ord[bestThis];
			thinkScore=bestRaw;
			for(int j=bestThis;j>0;j--)ord[j]=ord[j-1];
			ord[0]=best;
		}
		if(abortS!=0)break;
		thinkDepth=depth;
		if(bestRaw>=WIN-100)break;         // a forced win is found
		if(bestRaw<=-WIN+100)break;        // lost anyway
		if(Time()-tStart>tLimit*0.3)break; // the next depth won't finish
	}
	return best;
}

#endif
