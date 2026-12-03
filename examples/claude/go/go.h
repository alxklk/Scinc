// go.h: the rules of Go (captures, suicide, ko, passing, area scoring) and
// the computer player (Monte Carlo tree search) of go.cpp, without any
// drawing, so tests can use them too (claude/tests/go_rules.cpp).
// Call SetSize(9), (13) or (19) first; it clears the board.
#ifndef GO_H
#define GO_H

// ---------------------------------------------------------------- board

// The board has a border: point (r, c), r and c from 0, is (r+1)*W+c+1 with
// W=N+2, and the frame around it is OFF. r=0 is the top row. 0 is a border
// point, so 0 also means "no point" (and "pass" as a move).
#define EMPTY 0
#define BLACK 1
#define WHITE 2
#define OFF 3
#define MAXP 441        // 21*21
#define PASS 0

int N=9;
int W=11;
int NP=121;
int bd[MAXP];
// strings (groups of connected stones): every stone knows its string's
// root; the stones of a string form a circular list; the root keeps the
// size and the pseudo-liberties: for each stone, its empty neighbours,
// counted again for each stone. They are 0 exactly when the string has no
// liberty, and a string touching point p k times has a liberty other than p
// exactly when its count is above k.
int grp[MAXP];
int nxt[MAXP];
int plib[MAXP];
int gsize[MAXP];

int side=BLACK;          // to move
int ko=0;                // the point the simple ko rule forbids now, or 0
int passes=0;            // passes in a row
int caps[3];             // stones taken, by the colour that took them
int lastMove=0;
float komi=7.5;

int DIR[4];
int DIAG[4];
int pts[361];            // the points of the board, in order

void SetSize(int n)
{
	N=n;
	W=n+2;
	NP=W*W;
	DIR[0]=-W;
	DIR[1]=-1;
	DIR[2]=1;
	DIR[3]=W;
	DIAG[0]=-W-1;
	DIAG[1]=-W+1;
	DIAG[2]=W-1;
	DIAG[3]=W+1;
	for(int i=0;i<MAXP;i++)
	{
		bd[i]=OFF;
		grp[i]=0;
		nxt[i]=0;
		plib[i]=0;
		gsize[i]=0;
	}
	int k=0;
	for(int r=0;r<N;r++)
	{
		for(int c=0;c<N;c++)
		{
			int p=(r+1)*W+c+1;
			bd[p]=EMPTY;
			pts[k]=p;
			k++;
		}
	}
	side=BLACK;
	ko=0;
	passes=0;
	caps[0]=0;
	caps[1]=0;
	caps[2]=0;
	lastMove=0;
}

int RowOf(int p)
{
	return p/W-1;
}
int ColOf(int p)
{
	return p%W-1;
}
int Pt(int r, int c)
{
	return (r+1)*W+c+1;
}

int IsStone(int v)
{
	if(v==BLACK||v==WHITE)return 1;
	return 0;
}

// how many neighbours of p belong to string g
int Touch(int g, int p)
{
	int k=0;
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		if(IsStone(bd[n])!=0)
		{
			if(grp[n]==g)k++;
		}
	}
	return k;
}

// may colour c play at p? (empty, not the ko point, not suicide)
int Legal(int p, int c)
{
	if(bd[p]!=EMPTY)return 0;
	if(p==ko)return 0;
	for(int d=0;d<4;d++)
	{
		if(bd[p+DIR[d]]==EMPTY)return 1;
	}
	int o=3-c;
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		int v=bd[n];
		if(v==c)
		{
			int g=grp[n];
			if(plib[g]>Touch(g,p))return 1;    // stays alive through another liberty
		}
		else if(v==o)
		{
			int g=grp[n];
			if(plib[g]==Touch(g,p))return 1;   // takes the string
		}
	}
	return 0;
}

void Merge(int a, int b)
{
	// the smaller string joins the bigger one
	if(gsize[a]<gsize[b])
	{
		int t=a;
		a=b;
		b=t;
	}
	int s=b;
	int n=gsize[b];
	for(int i=0;i<n;i++)
	{
		grp[s]=a;
		s=nxt[s];
	}
	int t=nxt[a];
	nxt[a]=nxt[b];
	nxt[b]=t;
	gsize[a]+=gsize[b];
	plib[a]+=plib[b];
}

int lastTaken=0;         // a stone the last capture removed

// takes string g off the board; returns its size
int Remove(int g)
{
	int n=gsize[g];
	int s=g;
	for(int i=0;i<n;i++)
	{
		bd[s]=EMPTY;
		lastTaken=s;
		s=nxt[s];
	}
	for(int i=0;i<n;i++)
	{
		for(int d=0;d<4;d++)
		{
			int q=s+DIR[d];
			if(IsStone(bd[q])!=0)plib[grp[q]]++;
		}
		s=nxt[s];
	}
	return n;
}

// plays a legal move p (or PASS) for the side to move; returns the number
// of stones taken
int Play(int p)
{
	int c=side;
	int o=3-c;
	side=o;
	lastMove=p;
	if(p==PASS)
	{
		passes++;
		ko=0;
		return 0;
	}
	passes=0;
	bd[p]=c;
	grp[p]=p;
	nxt[p]=p;
	plib[p]=0;
	gsize[p]=1;
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		int v=bd[n];
		if(v==EMPTY)plib[p]++;
		else if(v==BLACK||v==WHITE)plib[grp[n]]--;
	}
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		if(bd[n]==c)
		{
			if(grp[n]!=grp[p])Merge(grp[p],grp[n]);
		}
	}
	int taken=0;
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		if(bd[n]==o)
		{
			if(plib[grp[n]]==0)taken+=Remove(grp[n]);
		}
	}
	caps[c]+=taken;
	ko=0;
	int g=grp[p];
	if(taken==1&&gsize[g]==1&&plib[g]==1)ko=lastTaken;
	return taken;
}

// up to two liberties of string g: their number (0, 1 or 2 meaning "2 or
// more"); the first is in lib1
int lib1=0;
int Libs2(int g)
{
	int n=gsize[g];
	int s=g;
	int k=0;
	for(int i=0;i<n;i++)
	{
		for(int d=0;d<4;d++)
		{
			int q=s+DIR[d];
			if(bd[q]==EMPTY)
			{
				if(k==0)
				{
					lib1=q;
					k=1;
				}
				else if(q!=lib1)return 2;
			}
		}
		s=nxt[s];
	}
	return k;
}

// an eye of colour c: all neighbours c (or the edge), and the diagonals
// held well enough that it can't become false
int IsEye(int p, int c)
{
	for(int d=0;d<4;d++)
	{
		int v=bd[p+DIR[d]];
		if(v!=c&&v!=OFF)return 0;
	}
	int o=3-c;
	int bad=0;
	int edge=0;
	for(int d=0;d<4;d++)
	{
		int v=bd[p+DIAG[d]];
		if(v==o)bad++;
		if(v==OFF)edge=1;
	}
	if(edge!=0)
	{
		if(bad==0)return 1;
		return 0;
	}
	if(bad<=1)return 1;
	return 0;
}

// ---------------------------------------------------------------- copies

// the whole position, in slot k of a store, to come back to
#define NSLOT 2
int sBd[882];            // NSLOT*MAXP
int sGrp[882];
int sNxt[882];
int sPlib[882];
int sSize[882];
int sSide[NSLOT];
int sKo[NSLOT];
int sPass[NSLOT];
int sCaps[6];
int sLast[NSLOT];

void Save(int k)
{
	int o=k*MAXP;
	for(int i=0;i<NP;i++)
	{
		sBd[o+i]=bd[i];
		sGrp[o+i]=grp[i];
		sNxt[o+i]=nxt[i];
		sPlib[o+i]=plib[i];
		sSize[o+i]=gsize[i];
	}
	sSide[k]=side;
	sKo[k]=ko;
	sPass[k]=passes;
	sCaps[k*3+1]=caps[1];
	sCaps[k*3+2]=caps[2];
	sLast[k]=lastMove;
}

void Restore(int k)
{
	int o=k*MAXP;
	for(int i=0;i<NP;i++)
	{
		bd[i]=sBd[o+i];
		grp[i]=sGrp[o+i];
		nxt[i]=sNxt[o+i];
		plib[i]=sPlib[o+i];
		gsize[i]=sSize[o+i];
	}
	side=sSide[k];
	ko=sKo[k];
	passes=sPass[k];
	caps[1]=sCaps[k*3+1];
	caps[2]=sCaps[k*3+2];
	lastMove=sLast[k];
}

// ---------------------------------------------------------------- scoring

// Area scoring: a colour's stones plus the empty points it surrounds (every
// region of empty points, with the dead stones in it, that touches only
// that colour). dead[p]!=0 marks a dead stone. Results in scB, scW
// (without komi); own[p]: who has point p (0: nobody).
int dead[MAXP];
int own[MAXP];
int fill[MAXP];
int stk[MAXP];
int scB=0;
int scW=0;

void ClearDead()
{
	for(int i=0;i<MAXP;i++)dead[i]=0;
}

void AreaScore()
{
	scB=0;
	scW=0;
	for(int i=0;i<NP;i++)
	{
		own[i]=0;
		fill[i]=0;
	}
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		int v=bd[p];
		if(IsStone(v)!=0&&dead[p]==0)
		{
			own[p]=v;
			continue;
		}
		if(fill[p]!=0)continue;
		// a region: empty points and dead stones
		int n=0;
		int sp2=0;
		int touchB=0;
		int touchW=0;
		stk[sp2]=p;
		sp2++;
		fill[p]=1;
		int first=p;
		while(sp2>0)
		{
			sp2--;
			int q=stk[sp2];
			n++;
			for(int d=0;d<4;d++)
			{
				int r=q+DIR[d];
				int w=bd[r];
				if(w==OFF)continue;
				if(IsStone(w)!=0&&dead[r]==0)
				{
					if(w==BLACK)touchB=1;
					else touchW=1;
					continue;
				}
				if(fill[r]!=0)continue;
				fill[r]=1;
				stk[sp2]=r;
				sp2++;
			}
		}
		int who=0;
		if(touchB!=0&&touchW==0)who=BLACK;
		if(touchW!=0&&touchB==0)who=WHITE;
		// mark the region with its owner: fill it again
		sp2=0;
		stk[sp2]=first;
		sp2++;
		fill[first]=2;
		while(sp2>0)
		{
			sp2--;
			int q=stk[sp2];
			own[q]=who;
			for(int d=0;d<4;d++)
			{
				int r=q+DIR[d];
				int w=bd[r];
				if(w==OFF)continue;
				if(IsStone(w)!=0&&dead[r]==0)continue;
				if(fill[r]==2)continue;
				fill[r]=2;
				stk[sp2]=r;
				sp2++;
			}
		}
	}
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		if(own[p]==BLACK)scB++;
		if(own[p]==WHITE)scW++;
	}
}

// ---------------------------------------------------------------- playouts

int seed=1234567;
int rnd(int n)
{
	seed=(seed*1103515245+12345)&0x7fffffff;
	return ((seed>>8)&0x7fffff)%n;
}

int amaf[MAXP];          // who played each point first in a simulation

// The move a playout makes for the side to move: take a string the last
// move left in atari, or save an own one by extending, else a random legal
// point that doesn't fill an own eye. PASS when there is none.
int PolicyMove()
{
	int c=side;
	int lm=lastMove;
	if(lm!=PASS)
	{
		int st=rnd(4);
		for(int j=0;j<4;j++)
		{
			int n=lm+DIR[(st+j)&3];
			int v=bd[n];
			if(IsStone(v)==0)continue;
			int g=grp[n];
			if(plib[g]>3*gsize[g])continue;      // plenty of liberties
			if(Libs2(g)!=1)continue;
			int l=lib1;
			if(Legal(l,c)==0)continue;
			if(v!=c)return l;                     // take it
			// extend: only if the string gets out of atari
			int free=0;
			for(int d=0;d<4;d++)
			{
				if(bd[l+DIR[d]]==EMPTY)free++;
			}
			if(free>=2)return l;
		}
	}
	int n=N*N;
	int st=rnd(n);
	for(int k=0;k<n;k++)
	{
		int i=st+k;
		if(i>=n)i-=n;
		int p=pts[i];
		if(bd[p]!=EMPTY)continue;
		if(Legal(p,c)==0)continue;
		if(IsEye(p,c)!=0)continue;
		return p;
	}
	return PASS;
}

// plays the position out to the end; returns the winner, and fills amaf
int Playout()
{
	int maxMoves=N*N*3;
	for(int i=0;i<maxMoves;i++)
	{
		if(passes>=2)break;
		int c=side;
		int p=PolicyMove();
		Play(p);
		if(p!=PASS)
		{
			if(amaf[p]==0)amaf[p]=c;
		}
	}
	// at the end almost every empty point is an eye: a point is its
	// neighbours' when they are all one colour
	int b=0;
	int w=0;
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		int v=bd[p];
		if(v==BLACK)b++;
		else if(v==WHITE)w++;
		else
		{
			int nb=0;
			int nw=0;
			for(int d=0;d<4;d++)
			{
				int q=bd[p+DIR[d]];
				if(q==BLACK)nb++;
				if(q==WHITE)nw++;
			}
			if(nb>0&&nw==0)b++;
			if(nw>0&&nb==0)w++;
		}
	}
	if(b-w>komi)return BLACK;
	return WHITE;
}

// ---------------------------------------------------------------- tree search

// Monte Carlo tree search: each simulation walks down the tree choosing the
// most promising move, adds the moves of the position it reaches, plays the
// game out at random (Playout), and counts the result for every move on the
// way. RAVE: each node's moves also learn from every simulation in which
// the same side played that point later on, which makes the first few
// hundred simulations far more useful.
#define MAXNODE 200000
int nMove[MAXNODE];
int nFirst[MAXNODE];     // first child; -1: not expanded
int nCount[MAXNODE];
int nVis[MAXNODE];
float nWin[MAXNODE];     // for the side that made nMove
int rVis[MAXNODE];
float rWin[MAXNODE];
int nNodes=0;

int NewNode(int m)
{
	int k=nNodes;
	nNodes++;
	nMove[k]=m;
	nFirst[k]=-1;
	nCount[k]=0;
	nVis[k]=0;
	nWin[k]=0;
	rVis[k]=0;
	rWin[k]=0;
	return k;
}

// What a move is worth before any simulation, as made-up results that the
// real ones soon outweigh: taking stones is good; the first and second
// lines are poor far from other stones (random playouts like them too much).
void Prior(int k, int p, int c)
{
	int o=3-c;
	int pv=10;
	int pw=5;
	for(int d=0;d<4;d++)
	{
		int n=p+DIR[d];
		if(bd[n]==o)
		{
			if(plib[grp[n]]==Touch(grp[n],p))
			{
				pw=9;              // takes the string
			}
		}
	}
	if(pw==5)
	{
		int r=RowOf(p);
		int cc=ColOf(p);
		int line=r;
		if(cc<line)line=cc;
		if(N-1-r<line)line=N-1-r;
		if(N-1-cc<line)line=N-1-cc;
		if(line<=1)
		{
			// any stone within two points?
			int near=0;
			for(int dr=-2;dr<=2;dr++)
			{
				for(int dc=-2;dc<=2;dc++)
				{
					int rr=r+dr;
					int c2=cc+dc;
					if(rr<0||rr>=N||c2<0||c2>=N)continue;
					if(IsStone(bd[Pt(rr,c2)])!=0)near=1;
				}
			}
			if(near==0)
			{
				pw=1;
				if(line==1)pw=3;
			}
		}
	}
	nVis[k]=pv;
	nWin[k]=pw;
	rVis[k]=pv*2;
	rWin[k]=pw*2;
}

// the moves of the current position, as children of node k: the legal
// points that don't fill an own eye, and passing
void Expand(int k)
{
	int c=side;
	int n=N*N;
	if(nNodes+n+2>=MAXNODE)return;
	nFirst[k]=nNodes;
	int cnt=0;
	for(int i=0;i<n;i++)
	{
		int p=pts[i];
		if(bd[p]!=EMPTY)continue;
		if(Legal(p,c)==0)continue;
		if(IsEye(p,c)!=0)continue;
		int k2=NewNode(p);
		Prior(k2,p,c);
		cnt++;
	}
	NewNode(PASS);
	cnt++;
	nCount[k]=cnt;
}

int level=1;            // 0 easy, 1 medium, 2 hard
int fixedSims=0;        // >0: exactly this many simulations, no clock (tests)
int sims=0;
float tStart=0;
float tLimit=2;
float winRate=0.5;      // the chosen move's, for the side that plays it

int path[800];
int pathC[800];          // the side to move at each node of the path

// natural logarithm (the interpreter has exp but not log)
float Ln(float x)
{
	float k=0;
	while(x>2)
	{
		x=x/2.718281828;
		k+=1.0;
	}
	// ln(x) for x in (0, 2]: 2*atanh((x-1)/(x+1)) as a series
	float y=(x-1)/(x+1);
	float y2=y*y;
	float s=y;
	float t=y;
	for(int i=1;i<8;i++)
	{
		t=t*y2;
		s+=t/(2*i+1);
	}
	return k+2*s;
}

float Value(int ch, int parentVis)
{
	int v=nVis[ch];
	int rv=rVis[ch];
	float q=0.5;
	if(v>0)q=nWin[ch]/v;
	float rq=0.5;
	if(rv>0)rq=rWin[ch]/rv;
	float beta=0;
	if(rv>0)beta=rv/(rv+v+rv*v/800.0);
	float val=(1-beta)*q+beta*rq;
	if(v==0&&rv==0)val=0.9;
	if(nMove[ch]==PASS)
	{
		// passing early is almost never right; let it prove itself
		if(v<20)val=val*0.5;
	}
	return val+0.08*sqrt(Ln(parentVis+1.0)/(v+1.0));
}

void Simulate()
{
	Restore(0);
	for(int i=0;i<NP;i++)amaf[i]=0;
	int k=0;
	int depth=0;
	path[0]=0;
	pathC[0]=side;
	while(nFirst[k]>=0&&nCount[k]>0)
	{
		if(passes>=2)break;
		int best=-1;
		float bv=-1;
		int f=nFirst[k];
		int pv=nVis[k];
		for(int i=0;i<nCount[k];i++)
		{
			int ch=f+i;
			float v=Value(ch,pv);
			if(v>bv)
			{
				bv=v;
				best=ch;
			}
		}
		int m=nMove[best];
		if(m!=PASS)
		{
			// the tree's move may have become illegal (ko)
			if(Legal(m,side)==0)break;
		}
		int c=side;
		Play(m);
		if(m!=PASS)
		{
			if(amaf[m]==0)amaf[m]=c;
		}
		k=best;
		depth++;
		path[depth]=k;
		pathC[depth]=side;
		if(depth>=790)break;
	}
	if(nFirst[k]<0&&passes<2)
	{
		if(nVis[k]>=12||k==0)Expand(k);   // 10 made-up visits (Prior) + 2 real
	}
	int winner=Playout();
	// count the result along the path; nodes 1..depth are moves made by
	// the side to move at the node above
	for(int i=0;i<=depth;i++)
	{
		int nd=path[i];
		nVis[nd]++;
		if(i>0)
		{
			if(winner==pathC[i-1])nWin[nd]+=1.0;
		}
		// RAVE: the children of nd whose point the side to move there played
		// later in this simulation
		int s=pathC[i];
		if(nFirst[nd]>=0)
		{
			int f=nFirst[nd];
			float w=0;
			if(winner==s)w=1;
			for(int j=0;j<nCount[nd];j++)
			{
				int ch=f+j;
				int m=nMove[ch];
				if(m==PASS)continue;
				if(amaf[m]==s)
				{
					rVis[ch]++;
					rWin[ch]+=w;
				}
			}
		}
	}
	sims++;
}

// Which stones are dead at the end of a game: play the position out many
// times; a string whose points mostly end up the other colour's is dead.
int ownSum[MAXP];

void GuessDead()
{
	ClearDead();
	Save(1);
	for(int i=0;i<NP;i++)ownSum[i]=0;
	int runs=120;
	if(N>9)runs=60;
	if(N>13)runs=30;
	for(int r=0;r<runs;r++)
	{
		Restore(1);
		passes=0;
		for(int i=0;i<NP;i++)amaf[i]=0;
		Playout();
		for(int k=0;k<N*N;k++)
		{
			int p=pts[k];
			int v=bd[p];
			if(v==EMPTY)
			{
				int nb=0;
				int nw=0;
				for(int d=0;d<4;d++)
				{
					int q=bd[p+DIR[d]];
					if(q==BLACK)nb++;
					if(q==WHITE)nw++;
				}
				if(nb>0&&nw==0)v=BLACK;
				if(nw>0&&nb==0)v=WHITE;
			}
			if(v==BLACK)ownSum[p]++;
			if(v==WHITE)ownSum[p]--;
		}
	}
	Restore(1);
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		int v=bd[p];
		if(v==BLACK&&ownSum[p]*2<-runs)dead[p]=1;
		if(v==WHITE&&ownSum[p]*2>runs)dead[p]=1;
	}
	// a string is all dead or all alive: as most of its stones say
	for(int k=0;k<N*N;k++)
	{
		int p=pts[k];
		if(IsStone(bd[p])==0)continue;
		if(grp[p]!=p)continue;
		int n=gsize[p];
		int s=p;
		int d=0;
		for(int i=0;i<n;i++)
		{
			d+=dead[s];
			s=nxt[s];
		}
		int all=0;
		if(d*2>n)all=1;
		for(int i=0;i<n;i++)
		{
			dead[s]=all;
			s=nxt[s];
		}
	}
}

// the computer's move for the side to move (PASS or a point); -1: resign
int Think()
{
	// the opponent passed: pass too, ending the game, if the score (with
	// the dead stones as the scoring will guess them) is a win
	if(passes>=1)
	{
		GuessDead();
		AreaScore();
		ClearDead();
		float d=scB-scW-komi;
		if(side==WHITE)d=-d;
		if(d>0)
		{
			winRate=1;
			return PASS;
		}
	}
	Save(0);
	nNodes=0;
	NewNode(PASS);
	Expand(0);
	int maxSims=400;
	tLimit=10;
	if(level==1)
	{
		maxSims=100000;
		tLimit=2;
	}
	if(level==2)
	{
		maxSims=100000;
		tLimit=5;
	}
	if(fixedSims>0)
	{
		maxSims=fixedSims;
		tLimit=1000000;
	}
	tStart=Time();
	sims=0;
	while(sims<maxSims)
	{
		Simulate();
		if((sims&7)==0)
		{
			if(Time()-tStart>tLimit)break;
#ifdef WS_H
			Poll();
#endif
		}
	}
	Restore(0);
	int best=-1;
	int bv=-1;
	int f=nFirst[0];
	for(int i=0;i<nCount[0];i++)
	{
		int ch=f+i;
		if(nVis[ch]>bv)
		{
			bv=nVis[ch];
			best=ch;
		}
	}
	if(best<0)return PASS;
	winRate=0.5;
	if(nVis[best]>0)winRate=nWin[best]/nVis[best];
	if(winRate<0.08&&sims>=300)return -1;
	return nMove[best];
}

// marks string at p dead or alive (the other way round)
void ToggleDead(int p)
{
	if(IsStone(bd[p])==0)return;
	int g=grp[p];
	int n=gsize[g];
	int v=1-dead[p];
	int s=g;
	for(int i=0;i<n;i++)
	{
		dead[s]=v;
		s=nxt[s];
	}
}

#endif
