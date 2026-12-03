// morris.h: the rules (placing, moving, flying, mills and removals, the
// end of a game) and the computer player (alpha-beta search) of morris.cpp,
// without any drawing, so tests can use them too
// (claude/tests/morris_rules.cpp). Call InitMorris() once, then NewPosition().
#ifndef MORRIS_H
#define MORRIS_H

// ---------------------------------------------------------------- board

// The 24 points, in the usual names: columns a..g, rows 1..7 from the
// bottom (White's side).
//   a7 ------- d7 ------- g7
//   |   b6 --- d6 --- f6   |
//   |   |   c5 d5 e5   |   |
//   a4  b4  c4    e4  f4  g4
//   |   |   c3 d3 e3   |   |
//   |   b2 --- d2 --- f2   |
//   a1 ------- d1 ------- g1
int ptC[24];          // column 0..6
int ptR[24];          // row 0..6 (0 is row 1, at the bottom)
int millP[48];        // the 16 mills, 3 points each
int pMill[48];        // the two mills through each point
int adj[96];          // up to 4 neighbours per point
int adjN[24];

int bd[24];           // 1 white, -1 black, 0 empty
int side=1;           // to move: 1 white, -1 black
int hand[2];          // men still to place: [0] white, [1] black
int men[2];           // men on the board
int flying=1;         // a side down to three men may jump anywhere
int quiet=0;          // plies since a man was placed or removed
int hash=0;

int zP[48];
int zSide=0;
int zH[20];
int zseed=20261203;

int ZRnd()
{
	zseed=(zseed*1103515245+12345)&0x7fffffff;
	int a=(zseed>>8)&0xffff;
	zseed=(zseed*1103515245+12345)&0x7fffffff;
	int c=(zseed>>8)&0x7fff;
	return a|(c<<16);
}

int KI(int s)
{
	if(s>0)return 0;
	return 1;
}

void SetPt(int i, int c, int r)
{
	ptC[i]=c;
	ptR[i]=r;
}

void SetMill(int k, int a, int b2, int c)
{
	millP[k*3]=a;
	millP[k*3+1]=b2;
	millP[k*3+2]=c;
}

void Link(int a, int b2)
{
	adj[a*4+adjN[a]]=b2;
	adjN[a]++;
	adj[b2*4+adjN[b2]]=a;
	adjN[b2]++;
}

// the point at column c, row r, or -1
int PointAt(int c, int r)
{
	for(int i=0;i<24;i++)
	{
		if(ptC[i]==c&&ptR[i]==r)return i;
	}
	return -1;
}

void InitMorris()
{
	SetPt(0,0,6);SetPt(1,3,6);SetPt(2,6,6);
	SetPt(3,1,5);SetPt(4,3,5);SetPt(5,5,5);
	SetPt(6,2,4);SetPt(7,3,4);SetPt(8,4,4);
	SetPt(9,0,3);SetPt(10,1,3);SetPt(11,2,3);
	SetPt(12,4,3);SetPt(13,5,3);SetPt(14,6,3);
	SetPt(15,2,2);SetPt(16,3,2);SetPt(17,4,2);
	SetPt(18,1,1);SetPt(19,3,1);SetPt(20,5,1);
	SetPt(21,0,0);SetPt(22,3,0);SetPt(23,6,0);
	SetMill(0,0,1,2);SetMill(1,3,4,5);SetMill(2,6,7,8);SetMill(3,9,10,11);
	SetMill(4,12,13,14);SetMill(5,15,16,17);SetMill(6,18,19,20);SetMill(7,21,22,23);
	SetMill(8,0,9,21);SetMill(9,3,10,18);SetMill(10,6,11,15);SetMill(11,1,4,7);
	SetMill(12,16,19,22);SetMill(13,8,12,17);SetMill(14,5,13,20);SetMill(15,2,14,23);
	for(int i=0;i<24;i++)
	{
		adjN[i]=0;
		pMill[i*2]=-1;
		pMill[i*2+1]=-1;
	}
	// neighbours: the points next to each other in a mill
	for(int k=0;k<16;k++)
	{
		Link(millP[k*3],millP[k*3+1]);
		Link(millP[k*3+1],millP[k*3+2]);
		for(int j=0;j<3;j++)
		{
			int p=millP[k*3+j];
			if(pMill[p*2]<0)pMill[p*2]=k;
			else pMill[p*2+1]=k;
		}
	}
	for(int i=0;i<48;i++)zP[i]=ZRnd();
	zSide=ZRnd();
	for(int i=0;i<20;i++)zH[i]=ZRnd();
}

int HashAll()
{
	int h=0;
	for(int p=0;p<24;p++)
	{
		if(bd[p]>0)h=h^zP[p];
		if(bd[p]<0)h=h^zP[24+p];
	}
	if(side<0)h=h^zSide;
	h=h^zH[hand[0]]^zH[10+hand[1]];
	return h;
}

// ---------------------------------------------------------------- moves

// A move is one int: (from+1) | to<<5 | (removed+1)<<10; from -1 when a
// man is placed, removed -1 when no mill is closed.
int Mv(int from, int to, int rem)
{
	return (from+1)|(to<<5)|((rem+1)<<10);
}
int From(int m)
{
	return (m&31)-1;
}
int To(int m)
{
	return (m>>5)&31;
}
int Rem(int m)
{
	return ((m>>10)&31)-1;
}

#define MAXM 512
#define MAXPLY 64
#define UIPLY 64
#define EVPLY 65
#define NPLY 66
#define NMV 33792      // NPLY*MAXM
int mvN[NPLY];
int mv[NMV];
int mvS[NMV];

#define MAXSTK 1200
int sp=0;
int uMove[MAXSTK];
int uHash[MAXSTK];
int uQuiet[MAXSTK];

void NewPosition()
{
	for(int p=0;p<24;p++)bd[p]=0;
	side=1;
	hand[0]=9;
	hand[1]=9;
	men[0]=0;
	men[1]=0;
	quiet=0;
	sp=0;
	hash=HashAll();
	for(int i=0;i<NPLY;i++)mvN[i]=0;
}

// is the man of side s on p (or about to be) in a closed mill?
int MillAt(int p, int s)
{
	for(int j=0;j<2;j++)
	{
		int k=pMill[p*2+j];
		int a=millP[k*3];
		int b2=millP[k*3+1];
		int c=millP[k*3+2];
		if(bd[a]==s&&bd[b2]==s&&bd[c]==s)return 1;
	}
	return 0;
}

// the men of side s that a mill may remove: those not in a mill, or any
// when all of them are in mills
int remList[24];
int remN=0;

void Removable(int s)
{
	remN=0;
	for(int p=0;p<24;p++)
	{
		if(bd[p]!=s)continue;
		if(MillAt(p,s)!=0)continue;
		remList[remN]=p;
		remN++;
	}
	if(remN>0)return;
	for(int p=0;p<24;p++)
	{
		if(bd[p]!=s)continue;
		remList[remN]=p;
		remN++;
	}
}

int gPly=0;

void Add(int m)
{
	int n=mvN[gPly];
	if(n>=MAXM)return;
	mv[gPly*MAXM+n]=m;
	mvN[gPly]=n+1;
}

// a man of side s from `from` (-1: placed) to `to`: one move, or one per
// man it may remove when it closes a mill
void AddTo(int from, int to, int s)
{
	if(from>=0)bd[from]=0;
	bd[to]=s;
	int mill=MillAt(to,s);
	bd[to]=0;
	if(from>=0)bd[from]=s;
	if(mill==0)
	{
		Add(Mv(from,to,-1));
		return;
	}
	for(int i=0;i<remN;i++)Add(Mv(from,to,remList[i]));
}

int Flies(int s)
{
	int k=KI(s);
	if(flying!=0&&hand[k]==0&&men[k]==3)return 1;
	return 0;
}

// the legal moves of the side to move into list ply
int Gen(int ply)
{
	gPly=ply;
	mvN[ply]=0;
	int s=side;
	int k=KI(s);
	Removable(-s);
	if(hand[k]>0)
	{
		for(int p=0;p<24;p++)
		{
			if(bd[p]==0)AddTo(-1,p,s);
		}
		return mvN[ply];
	}
	int fly=Flies(s);
	for(int f=0;f<24;f++)
	{
		if(bd[f]!=s)continue;
		if(fly!=0)
		{
			for(int t=0;t<24;t++)
			{
				if(bd[t]==0)AddTo(f,t,s);
			}
		}
		else
		{
			for(int j=0;j<adjN[f];j++)
			{
				int t=adj[f*4+j];
				if(bd[t]==0)AddTo(f,t,s);
			}
		}
	}
	return mvN[ply];
}

void Make(int m)
{
	int from=From(m);
	int to=To(m);
	int rem=Rem(m);
	int s=side;
	int k=KI(s);
	uMove[sp]=m;
	uHash[sp]=hash;
	uQuiet[sp]=quiet;
	sp++;
	int h=hash^zH[hand[0]]^zH[10+hand[1]];
	int zo=0;
	if(s<0)zo=24;
	if(from<0)
	{
		hand[k]--;
		men[k]++;
		quiet=0;
	}
	else
	{
		bd[from]=0;
		h=h^zP[zo+from];
		quiet++;
	}
	bd[to]=s;
	h=h^zP[zo+to];
	if(rem>=0)
	{
		bd[rem]=0;
		h=h^zP[24-zo+rem];
		men[1-k]--;
		quiet=0;
	}
	h=h^zH[hand[0]]^zH[10+hand[1]];
	side=-s;
	hash=h^zSide;
}

void Unmake()
{
	sp--;
	int m=uMove[sp];
	side=-side;
	int s=side;
	int k=KI(s);
	int from=From(m);
	int to=To(m);
	int rem=Rem(m);
	bd[to]=0;
	if(from<0)
	{
		hand[k]++;
		men[k]--;
	}
	else bd[from]=s;
	if(rem>=0)
	{
		bd[rem]=-s;
		men[1-k]++;
	}
	hash=uHash[sp];
	quiet=uQuiet[sp];
}

// the current position seen before since the last placement or removal
// (same side to move): how many times
int RepCount()
{
	int n=0;
	int i=sp-2;
	while(i>=0&&i>=sp-quiet)
	{
		if(uHash[i]==hash)n++;
		i-=2;
	}
	return n;
}

// The game is over for the side to move when it has fewer than three men
// left, or no move. Returns 1 then (lost), else 0.
int Lost()
{
	int k=KI(side);
	if(hand[k]+men[k]<3)return 1;
	if(Gen(EVPLY)==0)return 1;
	return 0;
}

// ---------------------------------------------------------------- notation

void PutPt(char* s, int at, int p)
{
	s[at]='a'+ptC[p];
	s[at+1]='1'+ptR[p];
}

// "d6" placed, "a1-a4" moved, "d6xg7" / "a1-a4xd7" with a man removed
void MoveText(int m, char* s)
{
	int at=0;
	if(From(m)>=0)
	{
		PutPt(s,0,From(m));
		s[2]='-';
		at=3;
	}
	PutPt(s,at,To(m));
	at+=2;
	if(Rem(m)>=0)
	{
		s[at]='x';
		PutPt(s,at+1,Rem(m));
		at+=3;
	}
	s[at]=0;
}

// ---------------------------------------------------------------- evaluation

// mill lines of side s with two men and the third point empty
int OpenMills(int s)
{
	int n=0;
	for(int k=0;k<16;k++)
	{
		int own=0;
		int emp=0;
		for(int j=0;j<3;j++)
		{
			int v=bd[millP[k*3+j]];
			if(v==s)own++;
			if(v==0)emp++;
		}
		if(own==2&&emp==1)n++;
	}
	return n;
}

int ClosedMills(int s)
{
	int n=0;
	for(int k=0;k<16;k++)
	{
		if(bd[millP[k*3]]==s&&bd[millP[k*3+1]]==s&&bd[millP[k*3+2]]==s)n++;
	}
	return n;
}

// men of side s that can't step anywhere, and the steps the rest have
int blockedN=0;
int stepsN=0;

void Mobility(int s)
{
	blockedN=0;
	stepsN=0;
	for(int p=0;p<24;p++)
	{
		if(bd[p]!=s)continue;
		int fr=0;
		for(int j=0;j<adjN[p];j++)
		{
			if(bd[adj[p*4+j]]==0)fr++;
		}
		if(fr==0)blockedN++;
		stepsN+=fr;
	}
}

// From White's side: men (on the board and still to place), mills closed
// and nearly closed, and once the men move, how free they are: a side that
// can't step loses, so blocked men and few steps count against it. The
// crossing points (d6, b4, f4, d2) are worth having while placing.
int EvalWhite()
{
	int s=(hand[0]+men[0]-hand[1]-men[1])*120;
	s+=(ClosedMills(1)-ClosedMills(-1))*10;
	int ow=OpenMills(1);
	int ob=OpenMills(-1);
	s+=(ow-ob)*18;
	if(hand[0]+hand[1]>0)
	{
		if(bd[4]!=0)s+=bd[4]*6;
		if(bd[10]!=0)s+=bd[10]*6;
		if(bd[13]!=0)s+=bd[13]*6;
		if(bd[19]!=0)s+=bd[19]*6;
	}
	Mobility(1);
	int bw=blockedN;
	int mw=stepsN;
	Mobility(-1);
	int bb=blockedN;
	int mb=stepsN;
	int moveW=1;
	if(hand[0]>0||Flies(1)!=0)moveW=0;
	int moveB=1;
	if(hand[1]>0||Flies(-1)!=0)moveB=0;
	if(moveW!=0)s+=mw*5-bw*6;
	if(moveB!=0)s-=mb*5-bb*6;
	// a man to fly with makes open mills deadlier
	if(Flies(1)!=0)s+=ow*20;
	if(Flies(-1)!=0)s-=ob*20;
	return s;
}

int Eval()
{
	return EvalWhite()*side+8;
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

#define TTN 65536
#define TTMASK 65535
int ttKey[TTN];
int ttMove[TTN];
int ttScore[TTN];
int ttDepth[TTN];
int ttFlag[TTN];

void ClearTT()
{
	for(int i=0;i<TTN;i++)
	{
		ttKey[i]=0;
		ttFlag[i]=0;
		ttMove[i]=0;
	}
}

// ordering: the remembered move, removals (of men in open mills first),
// closing the other side's open mill, the rest
void Score(int ply, int n, int best)
{
	int s=side;
	for(int i=0;i<n;i++)
	{
		int k=ply*MAXM+i;
		int m=mv[k];
		int v=0;
		if(m==best)v=1000000;
		else
		{
			int r=Rem(m);
			if(r>=0)
			{
				v=10000;
				// a removed man that was part of an open mill
				for(int j=0;j<2;j++)
				{
					int q=pMill[r*2+j];
					int own=0;
					int emp=0;
					for(int u=0;u<3;u++)
					{
						int w=bd[millP[q*3+u]];
						if(w==-s)own++;
						if(w==0)emp++;
					}
					if(own==2&&emp==1)v+=100;
				}
			}
			int t=To(m);
			for(int j=0;j<2;j++)
			{
				int q=pMill[t*2+j];
				int opp=0;
				for(int u=0;u<3;u++)
				{
					if(bd[millP[q*3+u]]==-s)opp++;
				}
				if(opp==2)v+=500;
			}
		}
		mvS[k]=v;
	}
}

void Pick(int ply, int i, int n)
{
	int base=ply*MAXM;
	int bi=i;
	int bv=mvS[base+i];
	for(int j=i+1;j<n;j++)
	{
		if(mvS[base+j]>bv)
		{
			bv=mvS[base+j];
			bi=j;
		}
	}
	if(bi!=i)
	{
		int t=mv[base+i];
		mv[base+i]=mv[base+bi];
		mv[base+bi]=t;
		t=mvS[base+i];
		mvS[base+i]=mvS[base+bi];
		mvS[base+bi]=t;
	}
}

void Tick()
{
	nodes++;
	if((nodes&255)==0)
	{
		if(Time()-tStart>tLimit)abortS=1;
#ifdef WS_H
		Poll();    // keeps the window alive while the computer thinks
#endif
	}
}

int Search(int depth, int ply, int alpha, int beta)
{
	Tick();
	if(abortS!=0)return 0;
	int k=KI(side);
	if(hand[k]+men[k]<3)return -WIN+ply;
	if(quiet>=100)return 0;
	if(RepCount()>0)return 0;
	if(depth<=0)return Eval();
	if(ply>=MAXPLY-1)return Eval();

	int idx=hash&TTMASK;
	int ttm=0;
	if(ttKey[idx]==hash&&ttFlag[idx]!=0)
	{
		ttm=ttMove[idx];
		if(ttDepth[idx]>=depth)
		{
			int v=ttScore[idx];
			if(v>WIN-500)v-=ply;
			if(v<-WIN+500)v+=ply;
			int fl=ttFlag[idx];
			if(fl==1)return v;
			if(fl==2&&v>=beta)return v;
			if(fl==3&&v<=alpha)return v;
		}
	}

	int n=Gen(ply);
	if(n==0)return -WIN+ply;      // blocked
	Score(ply,n,ttm);
	int alpha0=alpha;
	int best=-INF;
	int bm=0;
	for(int i=0;i<n;i++)
	{
		Pick(ply,i,n);
		int m=mv[ply*MAXM+i];
		Make(m);
		int v=-Search(depth-1,ply+1,-beta,-alpha);
		Unmake();
		if(abortS!=0)return 0;
		if(v>best)
		{
			best=v;
			bm=m;
			if(v>alpha)
			{
				alpha=v;
				if(alpha>=beta)break;
			}
		}
	}
	int st=best;
	if(st>WIN-500)st+=ply;
	if(st<-WIN+500)st-=ply;
	ttKey[idx]=hash;
	ttMove[idx]=bm;
	ttScore[idx]=st;
	ttDepth[idx]=depth;
	ttFlag[idx]=1;
	if(best<=alpha0)ttFlag[idx]=3;
	if(best>=beta)ttFlag[idx]=2;
	return best;
}

int thinkDepth=0;
int thinkScore=0;      // without Easy's and Medium's noise

// Picks the computer's move: one of the moves of list 0.
int Think()
{
	int n=Gen(0);
	thinkDepth=0;
	thinkScore=0;
	if(n==0)return 0;
	if(n==1)return mv[0];
	int maxD=2;
	int noise=40;
	tLimit=1;
	if(level==1)
	{
		maxD=4;
		noise=6;
		tLimit=2;
	}
	if(level==2)
	{
		maxD=40;
		noise=0;
		tLimit=3;
	}
	tStart=Time();
	abortS=0;
	nodes=0;
	int ord[MAXM];
	Score(0,n,0);
	for(int i=0;i<n;i++)
	{
		Pick(0,i,n);
		ord[i]=mv[i];
	}
	int best=ord[0];
	for(int depth=1;depth<=maxD;depth++)
	{
		int alpha=-INF;
		int bestThis=-1;
		int bestV=-INF;
		int bestRaw=-INF;
		for(int j=0;j<n;j++)
		{
			int m=ord[j];
			Make(m);
			int a=alpha;
			if(noise>0)a=-INF;   // the noisy pick needs every score
			int v=-Search(depth-1,1,-INF,-a);
			Unmake();
			if(abortS!=0)break;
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
		if(bestThis>=0)
		{
			best=ord[bestThis];
			thinkScore=bestRaw;
			for(int j=bestThis;j>0;j--)ord[j]=ord[j-1];
			ord[0]=best;
		}
		if(abortS!=0)break;
		thinkDepth=depth;
		if(bestRaw>=WIN-500)break;
		if(bestRaw<=-WIN+500)break;
		if(Time()-tStart>tLimit*0.3)break;
	}
	return best;
}

#endif
