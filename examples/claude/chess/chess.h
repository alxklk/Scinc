// chess.h: the rules (legal moves, check, mate, draws, move names) and the
// computer player (alpha-beta search) of chess.cpp, without any drawing, so
// tests can use them too (claude/tests/chess_rules.cpp).
// Call InitChess() once first, then SetFen(START) or another position.
#ifndef CHESS_H
#define CHESS_H

// ---------------------------------------------------------------- board

#define PAWN 1
#define KNIGHT 2
#define BISHOP 3
#define ROOK 4
#define QUEEN 5
#define KING 6

// 0x88 board: square r*16+c, r=0 is the 8th rank (Black's side, the top),
// c=0 the a file. A square is off the board when (sq & 0x88) != 0, which
// catches every step off any edge. Pieces: +type white, -type black, 0 empty.
int b[128];
int side=1;          // to move: 1 white, -1 black
int castle=0;        // rights: 1 white O-O, 2 white O-O-O, 4 black O-O, 8 black O-O-O
int ep=-1;           // the square a pawn may capture onto en passant, or -1
int half=0;          // plies since a capture or a pawn move (the 50-move rule)
int fullmove=1;
int kpos[2];         // the kings: [0] white, [1] black
int hash=0;          // Zobrist key of the position

char* START="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

int KN[8];
int KG[8];
int DG[4];
int OR[4];
int cmask[128];      // castling rights kept when a move touches the square
int VAL[7];

int zP[1664];        // 13*128: (piece+6)*128+sq
int zSide=0;
int zC[16];
int zE[8];
int zseed=20261203;

int ZRnd()
{
	zseed=(zseed*1103515245+12345)&0x7fffffff;
	int a=(zseed>>8)&0xffff;
	zseed=(zseed*1103515245+12345)&0x7fffffff;
	int c=(zseed>>8)&0x7fff;
	return a|(c<<16);
}

int Abs(int x)
{
	if(x<0)return -x;
	return x;
}

int KI(int s)
{
	if(s>0)return 0;
	return 1;
}

int Z(int p, int sq)
{
	return zP[(p+6)*128+sq];
}

int HashAll()
{
	int h=0;
	for(int sq=0;sq<128;sq++)
	{
		if((sq&0x88)!=0)continue;
		if(b[sq]!=0)h=h^Z(b[sq],sq);
	}
	if(side<0)h=h^zSide;
	h=h^zC[castle];
	if(ep>=0)h=h^zE[ep&7];
	return h;
}

// ---------------------------------------------------------------- moves

// A move is one int: from | to<<7 | promotion piece type<<14 | flags<<17,
// flags 1 en passant, 2 castling, 4 a pawn's double step.
int Mv(int from, int to, int promo, int flag)
{
	return from|(to<<7)|(promo<<14)|(flag<<17);
}
int From(int m)
{
	return m&127;
}
int To(int m)
{
	return (m>>7)&127;
}
int Promo(int m)
{
	return (m>>14)&7;
}
int Flag(int m)
{
	return (m>>17)&7;
}

// Move lists, one per search ply plus one for the UI and one for naming
// moves, in flat arrays: move i of list ply is mv[ply*MAXM+i].
#define MAXM 256
#define MAXPLY 64
#define UIPLY 64
#define SANPLY 65
#define NPLY 66
#define NMV 16896      // NPLY*MAXM
int mvN[NPLY];
int mv[NMV];
int mvS[NMV];          // ordering scores
int gPly=0;
int gCaps=0;

// the moves made so far, game and search together, to take them back and to
// find repetitions: before move i, the position's key was uHash[i]
#define MAXSTK 1200
int sp=0;
int uMove[MAXSTK];
int uCap[MAXSTK];
int uCastle[MAXSTK];
int uEp[MAXSTK];
int uHalf[MAXSTK];
int uHash[MAXSTK];

void InitChess()
{
	KN[0]=-33;KN[1]=-31;KN[2]=-18;KN[3]=-14;
	KN[4]=14;KN[5]=18;KN[6]=31;KN[7]=33;
	KG[0]=-17;KG[1]=-16;KG[2]=-15;KG[3]=-1;
	KG[4]=1;KG[5]=15;KG[6]=16;KG[7]=17;
	DG[0]=-17;DG[1]=-15;DG[2]=15;DG[3]=17;
	OR[0]=-16;OR[1]=-1;OR[2]=1;OR[3]=16;
	VAL[0]=0;VAL[1]=100;VAL[2]=320;VAL[3]=330;VAL[4]=500;VAL[5]=900;VAL[6]=20000;
	for(int i=0;i<128;i++)
	{
		cmask[i]=15;
		b[i]=0;
	}
	cmask[116]=12;     // e1
	cmask[119]=14;     // h1
	cmask[112]=13;     // a1
	cmask[4]=3;        // e8
	cmask[7]=11;       // h8
	cmask[0]=7;        // a8
	for(int i=0;i<1664;i++)zP[i]=ZRnd();
	zSide=ZRnd();
	for(int i=0;i<16;i++)zC[i]=ZRnd();
	for(int i=0;i<8;i++)zE[i]=ZRnd();
	for(int i=0;i<NPLY;i++)mvN[i]=0;
	sp=0;
}

int PieceOf(int ch)
{
	int s=1;
	if(ch>='a'&&ch<='z')
	{
		s=-1;
		ch=ch-'a'+'A';
	}
	if(ch=='P')return PAWN*s;
	if(ch=='N')return KNIGHT*s;
	if(ch=='B')return BISHOP*s;
	if(ch=='R')return ROOK*s;
	if(ch=='Q')return QUEEN*s;
	if(ch=='K')return KING*s;
	return 0;
}

int LetterOf(int t)
{
	if(t==KNIGHT)return 'N';
	if(t==BISHOP)return 'B';
	if(t==ROOK)return 'R';
	if(t==QUEEN)return 'Q';
	if(t==KING)return 'K';
	return 'P';
}

// a position from FEN; the moves made so far are forgotten
void SetFen(char* f)
{
	for(int i=0;i<128;i++)b[i]=0;
	int i=0;
	int r=0;
	int c=0;
	while(f[i]!=0&&f[i]!=' ')
	{
		int ch=f[i];
		if(ch=='/')
		{
			r++;
			c=0;
		}
		else if(ch>='1'&&ch<='8')c+=ch-'0';
		else
		{
			if(r<8&&c<8)b[r*16+c]=PieceOf(ch);
			c++;
		}
		i++;
	}
	while(f[i]==' ')i++;
	side=1;
	if(f[i]=='b')side=-1;
	while(f[i]!=0&&f[i]!=' ')i++;
	while(f[i]==' ')i++;
	castle=0;
	while(f[i]!=0&&f[i]!=' ')
	{
		int ch=f[i];
		if(ch=='K')castle|=1;
		if(ch=='Q')castle|=2;
		if(ch=='k')castle|=4;
		if(ch=='q')castle|=8;
		i++;
	}
	while(f[i]==' ')i++;
	ep=-1;
	if(f[i]>='a'&&f[i]<='h')
	{
		int fc=f[i]-'a';
		int fr=f[i+1]-'1';
		ep=(7-fr)*16+fc;
		i+=2;
	}
	while(f[i]!=0&&f[i]!=' ')i++;
	while(f[i]==' ')i++;
	half=0;
	while(f[i]>='0'&&f[i]<='9')
	{
		half=half*10+f[i]-'0';
		i++;
	}
	while(f[i]==' ')i++;
	fullmove=0;
	while(f[i]>='0'&&f[i]<='9')
	{
		fullmove=fullmove*10+f[i]-'0';
		i++;
	}
	if(fullmove<1)fullmove=1;
	for(int sq=0;sq<128;sq++)
	{
		if((sq&0x88)!=0)continue;
		if(b[sq]==KING)kpos[0]=sq;
		if(b[sq]==-KING)kpos[1]=sq;
	}
	hash=HashAll();
	sp=0;
}

// Is sq attacked by side `by`?
int Attacked(int sq, int by)
{
	int t=0;
	if(by>0)
	{
		t=sq+15;
		if((t&0x88)==0)
		{
			if(b[t]==PAWN)return 1;
		}
		t=sq+17;
		if((t&0x88)==0)
		{
			if(b[t]==PAWN)return 1;
		}
	}
	else
	{
		t=sq-15;
		if((t&0x88)==0)
		{
			if(b[t]==-PAWN)return 1;
		}
		t=sq-17;
		if((t&0x88)==0)
		{
			if(b[t]==-PAWN)return 1;
		}
	}
	int kn=KNIGHT*by;
	int kg=KING*by;
	for(int i=0;i<8;i++)
	{
		t=sq+KN[i];
		if((t&0x88)==0)
		{
			if(b[t]==kn)return 1;
		}
		t=sq+KG[i];
		if((t&0x88)==0)
		{
			if(b[t]==kg)return 1;
		}
	}
	int bi=BISHOP*by;
	int ro=ROOK*by;
	int qu=QUEEN*by;
	for(int i=0;i<4;i++)
	{
		int d=DG[i];
		t=sq+d;
		while((t&0x88)==0)
		{
			int q=b[t];
			if(q!=0)
			{
				if(q==bi||q==qu)return 1;
				break;
			}
			t+=d;
		}
		d=OR[i];
		t=sq+d;
		while((t&0x88)==0)
		{
			int q=b[t];
			if(q!=0)
			{
				if(q==ro||q==qu)return 1;
				break;
			}
			t+=d;
		}
	}
	return 0;
}

int InCheck(int s)
{
	return Attacked(kpos[KI(s)],-s);
}

void Add(int m)
{
	int n=mvN[gPly];
	if(n>=MAXM)return;
	mv[gPly*MAXM+n]=m;
	mvN[gPly]=n+1;
}

// a pawn's move, as the four promotions on the last row (only the queen in
// the captures-only lists of the quiescence search)
void AddPawn(int from, int to, int capture)
{
	int r=to>>4;
	if(r==0||r==7)
	{
		Add(Mv(from,to,QUEEN,0));
		if(gCaps!=0)return;
		Add(Mv(from,to,KNIGHT,0));
		Add(Mv(from,to,ROOK,0));
		Add(Mv(from,to,BISHOP,0));
		return;
	}
	if(gCaps!=0&&capture==0)return;
	Add(Mv(from,to,0,0));
}

void Slide(int sq, int s, int d)
{
	int t=sq+d;
	while((t&0x88)==0)
	{
		int q=b[t]*s;
		if(q>0)return;
		if(q<0)
		{
			Add(Mv(sq,t,0,0));
			return;
		}
		if(gCaps==0)Add(Mv(sq,t,0,0));
		t+=d;
	}
}

// The pseudo-legal moves of side s into list ply (a move may leave the own
// king in check; Make it and test InCheck). caps: only captures and
// promotions. Returns their number.
int Gen(int s, int ply, int caps)
{
	gPly=ply;
	gCaps=caps;
	mvN[ply]=0;
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)
		{
			sq+=7;
			continue;
		}
		int p=b[sq]*s;
		if(p<=0)continue;
		if(p==PAWN)
		{
			int f=-16*s;
			int t=sq+f;
			if(b[t]==0)
			{
				AddPawn(sq,t,0);
				if(caps==0)
				{
					int r=sq>>4;
					int st=6;
					if(s<0)st=1;
					if(r==st)
					{
						if(b[t+f]==0)Add(Mv(sq,t+f,0,4));
					}
				}
			}
			for(int d=-1;d<=1;d+=2)
			{
				int t2=t+d;
				if((t2&0x88)!=0)continue;
				if(b[t2]*s<0)AddPawn(sq,t2,1);
				else if(t2==ep)Add(Mv(sq,t2,0,1));
			}
		}
		else if(p==KNIGHT||p==KING)
		{
			for(int i=0;i<8;i++)
			{
				int t=sq+KG[i];
				if(p==KNIGHT)t=sq+KN[i];
				if((t&0x88)!=0)continue;
				int q=b[t]*s;
				if(q>0)continue;
				if(caps!=0&&q==0)continue;
				Add(Mv(sq,t,0,0));
			}
			if(p==KING&&caps==0)
			{
				// castling: the king and the squares it crosses are not attacked
				if(s>0&&sq==116)
				{
					if((castle&1)!=0&&b[117]==0&&b[118]==0)
					{
						if(Attacked(116,-1)==0&&Attacked(117,-1)==0&&Attacked(118,-1)==0)Add(Mv(116,118,0,2));
					}
					if((castle&2)!=0&&b[115]==0&&b[114]==0&&b[113]==0)
					{
						if(Attacked(116,-1)==0&&Attacked(115,-1)==0&&Attacked(114,-1)==0)Add(Mv(116,114,0,2));
					}
				}
				if(s<0&&sq==4)
				{
					if((castle&4)!=0&&b[5]==0&&b[6]==0)
					{
						if(Attacked(4,1)==0&&Attacked(5,1)==0&&Attacked(6,1)==0)Add(Mv(4,6,0,2));
					}
					if((castle&8)!=0&&b[3]==0&&b[2]==0&&b[1]==0)
					{
						if(Attacked(4,1)==0&&Attacked(3,1)==0&&Attacked(2,1)==0)Add(Mv(4,2,0,2));
					}
				}
			}
		}
		else
		{
			if(p!=ROOK)
			{
				for(int i=0;i<4;i++)Slide(sq,s,DG[i]);
			}
			if(p!=BISHOP)
			{
				for(int i=0;i<4;i++)Slide(sq,s,OR[i]);
			}
		}
	}
	return mvN[ply];
}

void Make(int m)
{
	int from=From(m);
	int to=To(m);
	int fl=Flag(m);
	int pr=Promo(m);
	int p=b[from];
	int cap=b[to];
	uMove[sp]=m;
	uCastle[sp]=castle;
	uEp[sp]=ep;
	uHalf[sp]=half;
	uHash[sp]=hash;
	int h=hash;
	if(ep>=0)h=h^zE[ep&7];
	h=h^zC[castle];
	if((fl&1)!=0)
	{
		int cs=to+16*side;   // the pawn taken en passant, behind `to`
		cap=b[cs];
		b[cs]=0;
		h=h^Z(cap,cs);
	}
	else if(cap!=0)h=h^Z(cap,to);
	uCap[sp]=cap;
	sp++;
	h=h^Z(p,from);
	b[from]=0;
	int np=p;
	if(pr!=0)np=pr*side;
	b[to]=np;
	h=h^Z(np,to);
	if((fl&2)!=0)
	{
		int rf=from-4;
		int rt=from-1;
		if(to>from)
		{
			rf=from+3;
			rt=from+1;
		}
		int rk=b[rf];
		b[rt]=rk;
		b[rf]=0;
		h=h^Z(rk,rf)^Z(rk,rt);
	}
	if(p==KING)kpos[0]=to;
	if(p==-KING)kpos[1]=to;
	castle=castle&cmask[from]&cmask[to];
	h=h^zC[castle];
	ep=-1;
	if((fl&4)!=0)
	{
		ep=(from+to)/2;
		h=h^zE[ep&7];
	}
	if(p==PAWN||p==-PAWN||cap!=0)half=0;
	else half++;
	if(side<0)fullmove++;
	side=-side;
	h=h^zSide;
	hash=h;
}

void Unmake()
{
	sp--;
	int m=uMove[sp];
	side=-side;
	if(side<0)fullmove--;
	int from=From(m);
	int to=To(m);
	int fl=Flag(m);
	int p=b[to];
	if(Promo(m)!=0)p=PAWN*side;
	b[from]=p;
	b[to]=0;
	int cap=uCap[sp];
	if((fl&1)!=0)b[to+16*side]=cap;
	else b[to]=cap;
	if((fl&2)!=0)
	{
		int rf=from-4;
		int rt=from-1;
		if(to>from)
		{
			rf=from+3;
			rt=from+1;
		}
		b[rf]=b[rt];
		b[rt]=0;
	}
	if(p==KING)kpos[0]=from;
	if(p==-KING)kpos[1]=from;
	castle=uCastle[sp];
	ep=uEp[sp];
	half=uHalf[sp];
	hash=uHash[sp];
}

// the legal moves of the side to move into list ply
int GenLegal(int ply)
{
	int n=Gen(side,ply,0);
	int j=0;
	for(int i=0;i<n;i++)
	{
		int m=mv[ply*MAXM+i];
		Make(m);
		int bad=InCheck(-side);
		Unmake();
		if(bad==0)
		{
			mv[ply*MAXM+j]=m;
			j++;
		}
	}
	mvN[ply]=j;
	return j;
}

// ---------------------------------------------------------------- draws

// the current position seen before since the last capture or pawn move
// (same side to move, castling rights and en passant): how many times
int RepCount()
{
	int n=0;
	int i=sp-2;
	while(i>=0&&i>=sp-half)
	{
		if(uHash[i]==hash)n++;
		i-=2;
	}
	return n;
}

// neither side can mate: kings only, or one minor piece, or bishops all on
// squares of one colour
int Insufficient()
{
	int minors=0;
	int knights=0;
	int bLight=0;
	int bDark=0;
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)continue;
		int t=Abs(b[sq]);
		if(t==PAWN||t==ROOK||t==QUEEN)return 0;
		if(t==KNIGHT)
		{
			minors++;
			knights++;
		}
		if(t==BISHOP)
		{
			minors++;
			if((((sq>>4)+(sq&7))&1)==0)bLight++;
			else bDark++;
		}
	}
	if(minors<=1)return 1;
	if(knights==0)
	{
		if(bLight==0||bDark==0)return 1;
	}
	return 0;
}

// ---------------------------------------------------------------- names

void PutSq(char* s, int at, int sq)
{
	s[at]='a'+(sq&7);
	s[at+1]='8'-(sq>>4);
}

// Standard algebraic notation of legal move m in the current position:
// Nf3, exd5, O-O, e8=Q, with + for check and # for mate.
void San(int m, char* s)
{
	int from=From(m);
	int to=To(m);
	int p=b[from];
	int t=Abs(p);
	int at=0;
	if((Flag(m)&2)!=0)
	{
		s[0]='O';
		s[1]='-';
		s[2]='O';
		at=3;
		if(to<from)
		{
			s[3]='-';
			s[4]='O';
			at=5;
		}
	}
	else
	{
		int capture=0;
		if(b[to]!=0||(Flag(m)&1)!=0)capture=1;
		if(t==PAWN)
		{
			if(capture!=0)
			{
				s[at]='a'+(from&7);
				at++;
			}
		}
		else
		{
			s[at]=LetterOf(t);
			at++;
			// another piece of the kind could go there too: name the file,
			// or the rank, or both
			int n=GenLegal(SANPLY);
			int same=0;
			int sameF=0;
			int sameR=0;
			for(int i=0;i<n;i++)
			{
				int o=mv[SANPLY*MAXM+i];
				if(To(o)!=to)continue;
				if(From(o)==from)continue;
				if(b[From(o)]!=p)continue;
				same++;
				if((From(o)&7)==(from&7))sameF++;
				if((From(o)>>4)==(from>>4))sameR++;
			}
			if(same>0)
			{
				if(sameF==0)
				{
					s[at]='a'+(from&7);
					at++;
				}
				else if(sameR==0)
				{
					s[at]='8'-(from>>4);
					at++;
				}
				else
				{
					PutSq(s,at,from);
					at+=2;
				}
			}
		}
		if(capture!=0)
		{
			s[at]='x';
			at++;
		}
		PutSq(s,at,to);
		at+=2;
		if(Promo(m)!=0)
		{
			s[at]='=';
			s[at+1]=LetterOf(Promo(m));
			at+=2;
		}
	}
	Make(m);
	if(InCheck(side)!=0)
	{
		s[at]='+';
		if(GenLegal(SANPLY)==0)s[at]='#';
		at++;
	}
	Unmake();
	s[at]=0;
}

// ---------------------------------------------------------------- evaluation

int pfW[8];          // pawns per file
int pfB[8];
int wMaxR[8];        // the white pawn furthest back (largest r) per file, -1: none
int bMinR[8];        // the black pawn furthest back (smallest r) per file, 8: none

int CentreD(int sq)
{
	int r=sq>>4;
	int c=sq&7;
	int dr=r-4;
	if(r<4)dr=3-r;
	int dc=c-4;
	if(c<4)dc=3-c;
	return dr+dc;     // 0 in the four centre squares .. 6 in a corner
}

// From White's side: material, pawn structure (passed, doubled, isolated),
// pieces towards the centre, rooks on open files and the 7th rank, the king
// sheltered while there are pieces about and central in the endgame, and,
// when one side has only its king left, driving that king to the edge.
int EvalWhite()
{
	for(int f=0;f<8;f++)
	{
		pfW[f]=0;
		pfB[f]=0;
		wMaxR[f]=-1;
		bMinR[f]=8;
	}
	int matW=0;
	int matB=0;
	int phase=0;
	int bW=0;
	int bB=0;
	int pawnsW=0;
	int pawnsB=0;
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)continue;
		int p=b[sq];
		if(p==0)continue;
		int t=Abs(p);
		int r=sq>>4;
		int c=sq&7;
		if(p>0)matW+=VAL[t];
		else matB+=VAL[t];
		if(t==KNIGHT||t==BISHOP)phase+=1;
		if(t==ROOK)phase+=2;
		if(t==QUEEN)phase+=4;
		if(p==BISHOP)bW++;
		if(p==-BISHOP)bB++;
		if(p==PAWN)
		{
			pfW[c]++;
			pawnsW++;
			if(r>wMaxR[c])wMaxR[c]=r;
		}
		if(p==-PAWN)
		{
			pfB[c]++;
			pawnsB++;
			if(r<bMinR[c])bMinR[c]=r;
		}
	}
	if(phase>24)phase=24;
	int s=matW-matB;
	if(bW>=2)s+=30;
	if(bB>=2)s-=30;
	int kingMg=0;
	int kingEg=0;
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)continue;
		int p=b[sq];
		if(p==0)continue;
		int t=Abs(p);
		int r=sq>>4;
		int c=sq&7;
		int cd=CentreD(sq);
		if(p==PAWN)
		{
			int adv=6-r;
			s+=adv*adv*2;
			if(c==3||c==4)
			{
				if(adv>=1)s+=10;
			}
			// passed: no black pawn ahead on this file or the next ones
			int passed=1;
			for(int f=c-1;f<=c+1;f++)
			{
				if(f<0||f>7)continue;
				if(bMinR[f]<r)passed=0;
			}
			if(passed!=0)s+=10+adv*adv*(4+(24-phase)/3);
			if(pfW[c]>1)s-=10;
			int iso=1;
			if(c>0)
			{
				if(pfW[c-1]>0)iso=0;
			}
			if(c<7)
			{
				if(pfW[c+1]>0)iso=0;
			}
			if(iso!=0)s-=12;
		}
		else if(p==-PAWN)
		{
			int adv=r-1;
			s-=adv*adv*2;
			if(c==3||c==4)
			{
				if(adv>=1)s-=10;
			}
			int passed=1;
			for(int f=c-1;f<=c+1;f++)
			{
				if(f<0||f>7)continue;
				if(wMaxR[f]>r)passed=0;
			}
			if(passed!=0)s-=10+adv*adv*(4+(24-phase)/3);
			if(pfB[c]>1)s+=10;
			int iso=1;
			if(c>0)
			{
				if(pfB[c-1]>0)iso=0;
			}
			if(c<7)
			{
				if(pfB[c+1]>0)iso=0;
			}
			if(iso!=0)s+=12;
		}
		else if(t==KNIGHT)
		{
			int v=20-cd*8;
			if(p>0)s+=v;
			else s-=v;
		}
		else if(t==BISHOP)
		{
			int v=12-cd*4;
			if(p>0)s+=v;
			else s-=v;
		}
		else if(t==ROOK)
		{
			int v=0;
			int own=pfW[c];
			int opp=pfB[c];
			if(p<0)
			{
				own=pfB[c];
				opp=pfW[c];
			}
			if(own==0)
			{
				v+=10;
				if(opp==0)v+=10;
			}
			if(p>0&&r==1)v+=18;
			if(p<0&&r==6)v+=18;
			if(p>0)s+=v;
			else s-=v;
		}
		else if(t==QUEEN)
		{
			int v=6-cd*2;
			if(p>0)s+=v;
			else s-=v;
		}
		else
		{
			// the king: behind its pawns, to a side, in the middlegame;
			// towards the centre in the endgame
			int mg=0;
			int back=7-r;
			if(p<0)back=r;
			mg-=back*15;
			if(c<=2||c>=6)mg+=20;
			if(c==3||c==4)mg-=10;
			int fwd=-16;
			if(p<0)fwd=16;
			for(int dc=-1;dc<=1;dc++)
			{
				int t1=sq+fwd+dc;
				if((t1&0x88)!=0)continue;
				if(b[t1]==PAWN*(p/6))mg+=12;
				else
				{
					int t2=t1+fwd;
					if((t2&0x88)==0)
					{
						if(b[t2]==PAWN*(p/6))mg+=6;
					}
				}
			}
			int eg=12-cd*6;
			if(p>0)
			{
				kingMg+=mg;
				kingEg+=eg;
			}
			else
			{
				kingMg-=mg;
				kingEg-=eg;
			}
		}
	}
	s+=(kingMg*phase+kingEg*(24-phase))/24;

	// the mating side drives the lone king to the edge and brings its own
	// king up
	int lead=matW-matB;
	if(lead>=400&&pawnsB==0&&matB==VAL[KING])
	{
		int kd=Abs((kpos[0]>>4)-(kpos[1]>>4))+Abs((kpos[0]&7)-(kpos[1]&7));
		s+=CentreD(kpos[1])*20+(14-kd)*6;
	}
	if(-lead>=400&&pawnsW==0&&matW==VAL[KING])
	{
		int kd=Abs((kpos[0]>>4)-(kpos[1]>>4))+Abs((kpos[0]&7)-(kpos[1]&7));
		s-=CentreD(kpos[0])*20+(14-kd)*6;
	}
	return s;
}

// for the side to move, with a small bonus for having the move
int Eval()
{
	if(Insufficient()!=0)return 0;
	return EvalWhite()*side+10;
}

// ---------------------------------------------------------------- search

#define MATE 100000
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

// transposition table: what an earlier search found about a position
#define TTN 65536
#define TTMASK 65535
int ttKey[TTN];
int ttMove[TTN];
int ttScore[TTN];
int ttDepth[TTN];
int ttFlag[TTN];       // 0 empty, 1 exact, 2 at least (fail high), 3 at most

void ClearTT()
{
	for(int i=0;i<TTN;i++)
	{
		ttKey[i]=0;
		ttFlag[i]=0;
		ttMove[i]=0;
	}
}

int killer1[MAXPLY];
int killer2[MAXPLY];

// ordering scores of list ply: the remembered best move, then captures by
// most valuable victim and least valuable attacker, promotions, the killer
// moves (quiet moves that refuted a sibling)
void Score(int ply, int n, int best)
{
	for(int i=0;i<n;i++)
	{
		int k=ply*MAXM+i;
		int m=mv[k];
		int v=0;
		if(m==best)v=1000000;
		else
		{
			int cap=Abs(b[To(m)]);
			if((Flag(m)&1)!=0)cap=PAWN;
			if(cap!=0)v=100000+VAL[cap]*10-Abs(b[From(m)]);
			else if(Promo(m)!=0)v=90000+Promo(m);
			else if(ply<MAXPLY)
			{
				if(m==killer1[ply])v=80000;
				else if(m==killer2[ply])v=79000;
			}
		}
		mvS[k]=v;
	}
}

// moves the best remaining move of list ply to position i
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

// captures only, until the position is quiet
int Quiesce(int ply, int alpha, int beta)
{
	Tick();
	if(abortS!=0)return 0;
	int stand=Eval();
	if(stand>=beta)return stand;
	if(stand>alpha)alpha=stand;
	if(ply>=MAXPLY-1)return stand;
	int n=Gen(side,ply,1);
	Score(ply,n,0);
	for(int i=0;i<n;i++)
	{
		Pick(ply,i,n);
		int m=mv[ply*MAXM+i];
		Make(m);
		if(InCheck(-side)!=0)
		{
			Unmake();
			continue;
		}
		int v=-Quiesce(ply+1,-beta,-alpha);
		Unmake();
		if(abortS!=0)return 0;
		if(v>alpha)
		{
			alpha=v;
			if(alpha>=beta)return alpha;
		}
	}
	return alpha;
}

int HasPieces(int s)
{
	for(int sq=0;sq<120;sq++)
	{
		if((sq&0x88)!=0)continue;
		int p=b[sq]*s;
		if(p>=KNIGHT&&p<=QUEEN)return 1;
	}
	return 0;
}

int Search(int depth, int ply, int alpha, int beta, int nullOk)
{
	Tick();
	if(abortS!=0)return 0;
	if(half>=100)return 0;
	if(RepCount()>0)return 0;
	int inC=InCheck(side);
	if(inC!=0)depth++;         // a check is answered at full depth
	if(depth<=0)return Quiesce(ply,alpha,beta);
	if(ply>=MAXPLY-1)return Eval();

	int idx=hash&TTMASK;
	int ttm=0;
	if(ttKey[idx]==hash&&ttFlag[idx]!=0)
	{
		ttm=ttMove[idx];
		if(ttDepth[idx]>=depth)
		{
			int v=ttScore[idx];
			if(v>MATE-500)v-=ply;
			if(v<-MATE+500)v+=ply;
			int fl=ttFlag[idx];
			if(fl==1)return v;
			if(fl==2&&v>=beta)return v;
			if(fl==3&&v<=alpha)return v;
		}
	}

	// null move: if passing still keeps the score above beta, a real move
	// will too (not in check, and not with only pawns, where passing could
	// be the best move)
	if(nullOk!=0&&inC==0&&depth>=3&&beta<MATE-500)
	{
		if(HasPieces(side)!=0)
		{
			int oldEp=ep;
			int oldHash=hash;
			if(ep>=0)hash=hash^zE[ep&7];
			ep=-1;
			side=-side;
			hash=hash^zSide;
			uHash[sp]=oldHash;     // so repetition checks skip the null move
			uMove[sp]=0;
			int oldHalf=half;
			half=0;
			sp++;
			int v=-Search(depth-3,ply+1,-beta,-beta+1,0);
			sp--;
			half=oldHalf;
			side=-side;
			ep=oldEp;
			hash=oldHash;
			if(abortS!=0)return 0;
			if(v>=beta)return beta;
		}
	}

	int n=Gen(side,ply,0);
	Score(ply,n,ttm);
	int alpha0=alpha;
	int best=-INF;
	int bm=0;
	int legal=0;
	for(int i=0;i<n;i++)
	{
		Pick(ply,i,n);
		int m=mv[ply*MAXM+i];
		Make(m);
		if(InCheck(-side)!=0)
		{
			Unmake();
			continue;
		}
		legal++;
		int v=-Search(depth-1,ply+1,-beta,-alpha,1);
		Unmake();
		if(abortS!=0)return 0;
		if(v>best)
		{
			best=v;
			bm=m;
			if(v>alpha)
			{
				alpha=v;
				if(alpha>=beta)
				{
					if(b[To(m)]==0&&Promo(m)==0&&ply<MAXPLY)
					{
						if(killer1[ply]!=m)
						{
							killer2[ply]=killer1[ply];
							killer1[ply]=m;
						}
					}
					break;
				}
			}
		}
	}
	if(legal==0)
	{
		if(inC!=0)return -MATE+ply;   // checkmate
		return 0;                     // stalemate
	}
	int st=best;
	if(st>MATE-500)st+=ply;
	if(st<-MATE+500)st-=ply;
	ttKey[idx]=hash;
	ttMove[idx]=bm;
	ttScore[idx]=st;
	ttDepth[idx]=depth;
	ttFlag[idx]=1;
	if(best<=alpha0)ttFlag[idx]=3;
	if(best>=beta)ttFlag[idx]=2;
	return best;
}

int thinkDepth=0;      // the depth the last search finished
int thinkScore=0;      // its score, without Easy's and Medium's noise

// Picks the computer's move: one of the legal moves of list 0.
int Think()
{
	int n=GenLegal(0);
	thinkDepth=0;
	thinkScore=0;
	if(n==0)return 0;
	if(n==1)return mv[0];
	int maxD=2;
	int noise=70;
	tLimit=6;
	if(level==1)
	{
		maxD=4;
		noise=8;
	}
	if(level==2)
	{
		maxD=30;
		noise=0;
		tLimit=3;
	}
	tStart=Time();
	abortS=0;
	nodes=0;
	for(int i=0;i<MAXPLY;i++)
	{
		killer1[i]=0;
		killer2[i]=0;
	}
	int ord[MAXM];
	for(int i=0;i<n;i++)ord[i]=mv[i];
	// the first iteration tries captures first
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
			int v=-Search(depth-1,1,-INF,-a,1);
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
			// the best move goes first in the next iteration
			for(int j=bestThis;j>0;j--)ord[j]=ord[j-1];
			ord[0]=best;
		}
		if(abortS!=0)break;
		thinkDepth=depth;
		if(bestRaw>=MATE-500)break;        // a forced mate is found
		if(bestRaw<=-MATE+500)break;       // mated anyway
		if(Time()-tStart>tLimit*0.35)break; // the next depth won't finish
	}
	return best;
}

#endif
