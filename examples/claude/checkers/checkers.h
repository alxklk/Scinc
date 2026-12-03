// checkers.h: the rules (move generation for Eastern European and English
// checkers) and the computer player (alpha-beta search) of checkers.cpp, without any
// drawing, so tests can use them too (claude/tests/checkers_rules.cpp).
// Call InitRules() once first.
#ifndef CHECKERS_H
#define CHECKERS_H

// ---------------------------------------------------------------- rules

#define EE 0
#define EN 1
int rules=EE;
// Giveaway: the same moves, but the side that cannot move (has no pieces
// left, or is blocked) wins.
int giveaway=0;

// board: index r*8+c, r=0 at the top (Black's side), c=0 on the left.
// The dark squares are those with r+c odd; a1 (r=7, c=0) is dark.
// +1 white man, +2 white king, -1 black man, -2 black king, 0 empty.
// White sits at the bottom and moves up.
int bd[64];
int side=1;        // to move: 1 white, -1 black

int DR[4];
int DC[4];

int OnB(int r, int c)
{
	if(r<0)return 0;
	if(r>7)return 0;
	if(c<0)return 0;
	if(c>7)return 0;
	return 1;
}

int PromoRow(int s)
{
	if(s>0)return 0;
	return 7;
}

int IsKing(int p)
{
	if(p==2)return 1;
	if(p==-2)return 1;
	return 0;
}

// ---------------------------------------------------------------- moves

// The move lists, one per search ply, one for the UI (UIPLY) and one for the
// giveaway evaluation (EVPLY), in flat
// arrays: move k = ply*MAXM + i. A move is its path (from, landing squares),
// the captured squares with the pieces that stood there, and the piece before
// and after (a man may be promoted).
#define MAXM 96
#define MAXPLY 40
#define UIPLY 40
#define EVPLY 41
#define NPLY 42
#define MAXC 12
#define MAXP 14
#define NMV 4032       // NPLY*MAXM
#define NMC 48384      // NMV*MAXC
#define NMP 56448      // NMV*MAXP

int mvN[NPLY];
int mvCap[NPLY];   // the list holds captures (then it holds nothing else)
int mFrom[NMV];
int mTo[NMV];
int mOrig[NMV];
int mFinal[NMV];
int mCapN[NMV];
int mCaps[NMC];
int mCapP[NMC];
int mPathN[NMV];
int mPath[NMP];

// the capture search's state
int gPly=0;
int gSide=1;
int gFrom=0;
int gOrig=0;
int pth[MAXP];
int pthN=0;
int cst[MAXC];
int cstN=0;
int mark[64];      // pieces already jumped in this move: they still block

void InitRules()
{
	DR[0]=-1;DC[0]=-1;
	DR[1]=-1;DC[1]=1;
	DR[2]=1;DC[2]=-1;
	DR[3]=1;DC[3]=1;
	for(int i=0;i<64;i++)mark[i]=0;
	for(int i=0;i<NPLY;i++)
	{
		mvN[i]=0;
		mvCap[i]=0;
	}
}

void Record(int to, int king)
{
	int n=mvN[gPly];
	if(n>=MAXM)return;
	int k=gPly*MAXM+n;
	mFrom[k]=gFrom;
	mTo[k]=to;
	mOrig[k]=gOrig;
	mFinal[k]=gSide*(1+king);
	mCapN[k]=cstN;
	for(int i=0;i<cstN;i++)
	{
		mCaps[k*MAXC+i]=cst[i];
		mCapP[k*MAXC+i]=bd[cst[i]];
	}
	mPathN[k]=pthN;
	for(int i=0;i<pthN;i++)mPath[k*MAXP+i]=pth[i];
	mvN[gPly]=n+1;
}

// Can the piece of gSide on sq (lifted off the board) capture something?
int HasCap(int sq, int king)
{
	int r=sq>>3;
	int c=sq&7;
	for(int d=0;d<4;d++)
	{
		int dr=DR[d];
		int dc=DC[d];
		if(king==0)
		{
			if(rules==EN)
			{
				if(dr!=-gSide)continue;
			}
		}
		if(king!=0&&rules==EE)
		{
			int rr=r+dr;
			int cc=c+dc;
			while(OnB(rr,cc)!=0)
			{
				if(bd[rr*8+cc]!=0)break;
				rr+=dr;
				cc+=dc;
			}
			if(OnB(rr,cc)==0)continue;
			int s=rr*8+cc;
			if(mark[s]!=0)continue;
			if(bd[s]*gSide>0)continue;
			rr+=dr;
			cc+=dc;
			if(OnB(rr,cc)!=0)
			{
				if(bd[rr*8+cc]==0)return 1;
			}
		}
		else
		{
			int rr=r+dr*2;
			int cc=c+dc*2;
			if(OnB(rr,cc)==0)continue;
			int s=(r+dr)*8+c+dc;
			if(mark[s]!=0)continue;
			if(bd[s]*gSide>=0)continue;
			if(bd[rr*8+cc]==0)return 1;
		}
	}
	return 0;
}

// Follows every capture sequence from sq and records each complete one.
void CapDFS(int sq, int king)
{
	int r=sq>>3;
	int c=sq&7;
	for(int d=0;d<4;d++)
	{
		int dr=DR[d];
		int dc=DC[d];
		if(king==0)
		{
			if(rules==EN)
			{
				if(dr!=-gSide)continue;
			}
		}
		if(king!=0&&rules==EE)
		{
			int rr=r+dr;
			int cc=c+dc;
			while(OnB(rr,cc)!=0)
			{
				if(bd[rr*8+cc]!=0)break;
				rr+=dr;
				cc+=dc;
			}
			if(OnB(rr,cc)==0)continue;
			int s=rr*8+cc;
			if(mark[s]!=0)continue;
			if(bd[s]*gSide>0)continue;
			int land[8];
			int ln=0;
			rr+=dr;
			cc+=dc;
			while(OnB(rr,cc)!=0)
			{
				if(bd[rr*8+cc]!=0)break;
				land[ln]=rr*8+cc;
				ln++;
				rr+=dr;
				cc+=dc;
			}
			if(ln==0)continue;
			mark[s]=1;
			cst[cstN]=s;
			cstN++;
			// a king must land where it can go on capturing, if it can
			int cont[8];
			int any=0;
			for(int i=0;i<ln;i++)
			{
				cont[i]=HasCap(land[i],1);
				if(cont[i]!=0)any=1;
			}
			for(int i=0;i<ln;i++)
			{
				if(any!=0&&cont[i]==0)continue;
				pth[pthN]=land[i];
				pthN++;
				if(cont[i]!=0)CapDFS(land[i],1);
				else Record(land[i],1);
				pthN--;
			}
			cstN--;
			mark[s]=0;
		}
		else
		{
			int rr=r+dr*2;
			int cc=c+dc*2;
			if(OnB(rr,cc)==0)continue;
			int s=(r+dr)*8+c+dc;
			int l=rr*8+cc;
			if(mark[s]!=0)continue;
			if(bd[s]*gSide>=0)continue;
			if(bd[l]!=0)continue;
			mark[s]=1;
			cst[cstN]=s;
			cstN++;
			pth[pthN]=l;
			pthN++;
			int nk=king;
			int promo=0;
			if(king==0&&rr==PromoRow(gSide))
			{
				promo=1;
				nk=1;
			}
			if(promo!=0&&rules==EN)Record(l,1);   // the move ends on promotion
			else if(HasCap(l,nk)!=0)CapDFS(l,nk);
			else Record(l,nk);
			pthN--;
			cstN--;
			mark[s]=0;
		}
	}
}

// All legal moves of side s into list ply; returns how many.
int GenMoves(int s, int ply)
{
	gPly=ply;
	gSide=s;
	mvN[ply]=0;
	for(int sq=0;sq<64;sq++)
	{
		int p=bd[sq];
		if(p*s<=0)continue;
		int king=IsKing(p);
		bd[sq]=0;
		gFrom=sq;
		gOrig=p;
		pth[0]=sq;
		pthN=1;
		cstN=0;
		if(HasCap(sq,king)!=0)CapDFS(sq,king);
		bd[sq]=p;
	}
	if(mvN[ply]>0)
	{
		mvCap[ply]=1;
		return mvN[ply];
	}
	mvCap[ply]=0;
	for(int sq=0;sq<64;sq++)
	{
		int p=bd[sq];
		if(p*s<=0)continue;
		int king=IsKing(p);
		int r=sq>>3;
		int c=sq&7;
		gFrom=sq;
		gOrig=p;
		pth[0]=sq;
		pthN=2;
		cstN=0;
		for(int d=0;d<4;d++)
		{
			int dr=DR[d];
			int dc=DC[d];
			if(king==0&&dr!=-s)continue;
			int rr=r+dr;
			int cc=c+dc;
			while(OnB(rr,cc)!=0)
			{
				int t=rr*8+cc;
				if(bd[t]!=0)break;
				pth[1]=t;
				int nk=king;
				if(king==0&&rr==PromoRow(s))nk=1;
				Record(t,nk);
				if(king==0)break;
				if(rules==EN)break;
				rr+=dr;
				cc+=dc;
			}
		}
	}
	return mvN[ply];
}

void Make(int k)
{
	bd[mFrom[k]]=0;
	int n=mCapN[k];
	for(int i=0;i<n;i++)bd[mCaps[k*MAXC+i]]=0;
	bd[mTo[k]]=mFinal[k];
}

void Unmake(int k)
{
	bd[mTo[k]]=0;
	int n=mCapN[k];
	for(int i=0;i<n;i++)bd[mCaps[k*MAXC+i]]=mCapP[k*MAXC+i];
	bd[mFrom[k]]=mOrig[k];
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
float tLimit=2;

// From White's side: material, men's progress, the centre, the back row,
// kings on the long diagonal (Eastern European rules), and when ahead, fewer
// pieces left.
int EvalWhite()
{
	int s=0;
	int mw=0;
	int mb=0;
	int kv=250;
	if(rules==EE)kv=300;
	for(int sq=0;sq<64;sq++)
	{
		int p=bd[sq];
		if(p==0)continue;
		int r=sq>>3;
		int c=sq&7;
		int centre=0;
		if(r>=2&&r<=5&&c>=2&&c<=5)centre=1;
		if(p==1)
		{
			mw+=100;
			s+=(7-r)*5+centre*4;
			if(r==7)s+=8;
		}
		else if(p==-1)
		{
			mb+=100;
			s-=r*5+centre*4;
			if(r==0)s-=8;
		}
		else if(p==2)
		{
			mw+=kv;
			s+=centre*6;
			if(rules==EE&&r+c==7)s+=20;
		}
		else
		{
			mb+=kv;
			s-=centre*6;
			if(rules==EE&&r+c==7)s-=20;
		}
	}
	s+=mw-mb;
	if(mw+mb>0)s+=(mw-mb)*300/(mw+mb);
	return s;
}

// Giveaway, from White's side: every piece is a burden (a king, which is
// hard to get rid of, more so), and so is every move a side still has: the
// fewer moves, the sooner it is blocked or made to give pieces away.
int GiveawayWhite()
{
	int s=0;
	for(int sq=0;sq<64;sq++)
	{
		int p=bd[sq];
		if(p==1)s-=100;
		else if(p==-1)s+=100;
		else if(p==2)s-=160;
		else if(p==-2)s+=160;
	}
	int mw=GenMoves(1,EVPLY);
	int mb=GenMoves(-1,EVPLY);
	s+=(mb-mw)*6;
	return s;
}

int Eval(int s)
{
	if(giveaway!=0)return GiveawayWhite()*s;
	return EvalWhite()*s;
}

int Search(int s, int depth, int ply, int alpha, int beta)
{
	nodes++;
	if((nodes&255)==0)
	{
		if(Time()-tStart>tLimit)abortS=1;
#ifdef WS_H
		Poll();    // keeps the window alive while the computer thinks
#endif
	}
	if(abortS!=0)return 0;
	int n=GenMoves(s,ply);
	if(n==0)
	{
		if(giveaway!=0)return WIN-ply;    // blocked or out of pieces: a win
		return -WIN+ply;
	}
	if(ply>=MAXPLY-1)return Eval(s);
	if(depth<=0&&mvCap[ply]==0)return Eval(s);
	int best=-INF;
	for(int i=0;i<n;i++)
	{
		int k=ply*MAXM+i;
		Make(k);
		int v=-Search(-s,depth-1,ply+1,-beta,-alpha);
		Unmake(k);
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
int thinkScore=0;

// Picks the computer's move: an index into list 0.
int Think()
{
	int n=GenMoves(side,0);
	thinkDepth=0;
	if(n<=1)return 0;
	int maxD=2;
	int noise=60;
	tLimit=8;
	if(level==1)
	{
		maxD=6;
		noise=10;
	}
	if(level==2)
	{
		maxD=30;
		noise=0;
		tLimit=2;
	}
	tStart=Time();
	abortS=0;
	nodes=0;
	int ord[MAXM];
	for(int i=0;i<n;i++)ord[i]=i;
	int best=0;
	for(int depth=1;depth<=maxD;depth++)
	{
		int alpha=-INF;
		int bestThis=-1;
		int bestV=-INF;
		for(int j=0;j<n;j++)
		{
			int i=ord[j];
			int k=i;
			Make(k);
			int a=alpha;
			if(noise>0)a=-INF;   // the noisy pick needs every score
			int v=-Search(-side,depth-1,1,-INF,-a);
			Unmake(k);
			if(abortS!=0)break;
			if(noise>0)v+=rnd(noise*2+1)-noise;
			if(v>bestV)
			{
				bestV=v;
				bestThis=i;
				if(v>alpha)alpha=v;
			}
		}
		if(bestThis>=0)
		{
			best=bestThis;
			thinkScore=bestV;
			// the best move goes first in the next iteration
			int pos=0;
			for(int j=0;j<n;j++)
			{
				if(ord[j]==best)pos=j;
			}
			for(int j=pos;j>0;j--)ord[j]=ord[j-1];
			ord[0]=best;
		}
		if(abortS!=0)break;
		thinkDepth=depth;
		if(bestV>=WIN-200)break;          // a forced win is found
		if(bestV<=-WIN+200)break;         // lost anyway
		if(Time()-tStart>tLimit*0.4)break; // the next depth won't finish
	}
	return best;
}

#endif
