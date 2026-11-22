// The game behind sudoku.cpp and sudoku_tui.cpp, without any drawing: the rule
// tables, the backtracking and logic solvers, the puzzle generator, the game state
// with its moves, notes and undo, and saving to sudoku.sav.
//
// A front end calls SudokuInit once, then Load. NewPuzzle(level) makes and starts a
// game (it can take a moment at the top level, so show something first). Digits go
// in with Put (or Enter and Note), Undo and AutoNotes do what they say. The front end
// writes OnSolved, which CheckSolved calls when the grid is complete, and shows msg
// for a while after msgT, and flashCell after flashT (both Time()).
#ifndef SUDOKU_CORE_H
#define SUDOKU_CORE_H

void OnSolved();

int irand(int& seed)
{
	seed=(seed*1103515245+12345)&0x7ffffff;
	return seed;
}

int seed=6917832;

int Rnd(int n)
{
	return (irand(seed)>>8)%n;
}

// ---------------------------------------------------------------- tables
//
// A digit d (1..9) is bit d-1 of a candidate mask. The 27 units are the 9
// rows, 9 columns and 9 boxes; every cell belongs to three of them and
// sees 20 peers.

int popc[512];
int bitDigit[512];        // digit of a one-bit mask
int unitCell[27*9];
int cellUnit[81*3];       // row, column and box unit of a cell
int peer[81*20];
int boxOf[81];

void InitTables()
{
	for(int m=0;m<512;m++)
	{
		int n=0;
		int d=0;
		for(int b=0;b<9;b++)
			if(m&(1<<b))
			{
				n++;
				d=b+1;
			}
		popc[m]=n;
		bitDigit[m]=d;
	}
	for(int i=0;i<81;i++)
	{
		int r=i/9;
		int c=i%9;
		int b=(r/3)*3+c/3;
		boxOf[i]=b;
		cellUnit[i*3]=r;
		cellUnit[i*3+1]=9+c;
		cellUnit[i*3+2]=18+b;
	}
	for(int u=0;u<27;u++)
	{
		int k=0;
		for(int i=0;i<81;i++)
			if(cellUnit[i*3]==u||cellUnit[i*3+1]==u||cellUnit[i*3+2]==u)
			{
				unitCell[u*9+k]=i;
				k++;
			}
	}
	for(int i=0;i<81;i++)
	{
		int k=0;
		for(int j=0;j<81;j++)
		{
			if(j==i)continue;
			if(j/9==i/9||j%9==i%9||boxOf[j]==boxOf[i])
			{
				peer[i*20+k]=j;
				k++;
			}
		}
	}
}

int Sees(int a, int b)
{
	return a!=b&&(a/9==b/9||a%9==b%9||boxOf[a]==boxOf[b]);
}

// ---------------------------------------------------------------- backtracking
//
// Used to fill a random solved grid and to count the solutions of a puzzle
// (stopping at 2: all we need to know is whether it is unique).

int sg[81];
int rowM[9];
int colM[9];
int boxM[9];
int solCount=0;
int solLimit=1;
int randomFill=0;
int nodes=0;

void BtSetup(int* grid)
{
	for(int k=0;k<9;k++)
	{
		rowM[k]=0;
		colM[k]=0;
		boxM[k]=0;
	}
	for(int i=0;i<81;i++)
	{
		sg[i]=grid[i];
		if(grid[i]!=0)
		{
			int b=1<<(grid[i]-1);
			rowM[i/9]|=b;
			colM[i%9]|=b;
			boxM[boxOf[i]]|=b;
		}
	}
}

void BtRec()
{
	nodes++;
	int best=-1;
	int bestN=10;
	int bestMask=0;
	for(int i=0;i<81;i++)
	{
		if(sg[i]!=0)continue;
		int m=511&~(rowM[i/9]|colM[i%9]|boxM[boxOf[i]]);
		int n=popc[m];
		if(n<bestN)
		{
			best=i;
			bestN=n;
			bestMask=m;
			if(n<=1)break;
		}
	}
	if(best<0)
	{
		solCount++;
		return;
	}
	if(bestN==0)return;
	int r=best/9;
	int c=best%9;
	int bx=boxOf[best];
	int start=0;
	if(randomFill)start=Rnd(9);
	for(int k=0;k<9;k++)
	{
		int d=(start+k)%9;
		int b=1<<d;
		if(!(bestMask&b))continue;
		sg[best]=d+1;
		rowM[r]|=b;
		colM[c]|=b;
		boxM[bx]|=b;
		BtRec();
		if(solCount>=solLimit)return;   // keep sg[] as the found solution
		sg[best]=0;
		rowM[r]&=~b;
		colM[c]&=~b;
		boxM[bx]&=~b;
	}
}

// fill sol[] with a random solved grid
void RandomSolution(int* sol)
{
	int empty[81];
	for(int i=0;i<81;i++)empty[i]=0;
	BtSetup(empty);
	// a random first row keeps the search short and the grids varied
	for(int c=0;c<9;c++)sg[c]=c+1;
	for(int c=8;c>0;c--)
	{
		int j=Rnd(c+1);
		int t=sg[c];
		sg[c]=sg[j];
		sg[j]=t;
	}
	for(int c=0;c<9;c++)
	{
		int b=1<<(sg[c]-1);
		rowM[0]|=b;
		colM[c]|=b;
		boxM[c/3]|=b;
	}
	solCount=0;
	solLimit=1;
	randomFill=1;
	BtRec();
	randomFill=0;
	for(int i=0;i<81;i++)sol[i]=sg[i];
}

// number of solutions, 0, 1 or 2 (meaning "more than one")
int CountSolutions(int* grid)
{
	BtSetup(grid);
	solCount=0;
	solLimit=2;
	BtRec();
	return solCount;
}

// ---------------------------------------------------------------- logic solver
//
// Solves like a person does, with candidates, and reports the hardest
// technique it needed. The difficulty levels are defined by these:
//   T_BOX     box scanning: a digit that fits only one cell of its box, or
//             the last empty cell of a row, column or box
//   T_SINGLE  naked and hidden singles
//   T_LOCKED  locked candidates (pointing and claiming)
//   T_PAIR    naked and hidden pairs
//   T_TRIPLE  naked and hidden triples and quads
//   T_FISH    X-wing and swordfish
//   T_XYWING  XY-wing
// Every step is a sound deduction, so a puzzle the solver finishes has
// exactly one solution.

#define T_BOX 1
#define T_SINGLE 2
#define T_LOCKED 3
#define T_PAIR 4
#define T_TRIPLE 5
#define T_FISH 6
#define T_XYWING 7

int lv[81];       // values
int cand[81];     // candidate masks of empty cells
int nEmpty=0;

void LSetup(int* grid)
{
	nEmpty=0;
	for(int i=0;i<81;i++)
	{
		lv[i]=grid[i];
		cand[i]=0;
		if(grid[i]==0)
		{
			cand[i]=511;
			nEmpty++;
		}
	}
	for(int i=0;i<81;i++)
	{
		if(lv[i]==0)continue;
		int nb=~(1<<(lv[i]-1));
		for(int k=0;k<20;k++)cand[peer[i*20+k]]&=nb;
	}
}

void LPlace(int i, int d)
{
	lv[i]=d;
	cand[i]=0;
	nEmpty--;
	int nb=~(1<<(d-1));
	for(int k=0;k<20;k++)cand[peer[i*20+k]]&=nb;
}

int Singles()
{
	for(int i=0;i<81;i++)
		if(lv[i]==0&&popc[cand[i]]==1)
		{
			LPlace(i,bitDigit[cand[i]]);
			return 1;
		}
	for(int u=0;u<27;u++)
	{
		for(int d=0;d<9;d++)
		{
			int b=1<<d;
			int n=0;
			int at=-1;
			for(int k=0;k<9;k++)
			{
				int c=unitCell[u*9+k];
				if(lv[c]==d+1)
				{
					n=9;
					break;
				}
				if(cand[c]&b)
				{
					n++;
					at=c;
				}
			}
			if(n==1)
			{
				LPlace(at,d+1);
				return 1;
			}
		}
	}
	return 0;
}

// the easiest steps there are: the last empty cell of a unit, and a digit
// with only one place left in its box
int BoxSingles()
{
	for(int u=0;u<27;u++)
	{
		int n=0;
		int at=-1;
		for(int k=0;k<9;k++)
		{
			int c=unitCell[u*9+k];
			if(lv[c]==0)
			{
				n++;
				at=c;
			}
		}
		if(n==1&&popc[cand[at]]==1)
		{
			LPlace(at,bitDigit[cand[at]]);
			return 1;
		}
	}
	for(int u=18;u<27;u++)
	{
		for(int d=0;d<9;d++)
		{
			int b=1<<d;
			int n=0;
			int at=-1;
			for(int k=0;k<9;k++)
			{
				int c=unitCell[u*9+k];
				if(lv[c]==d+1)
				{
					n=9;
					break;
				}
				if(cand[c]&b)
				{
					n++;
					at=c;
				}
			}
			if(n==1)
			{
				LPlace(at,d+1);
				return 1;
			}
		}
	}
	return 0;
}

// remove mask m from cell c; 1 if something went
int Elim(int c, int m)
{
	if(cand[c]&m)
	{
		cand[c]&=~m;
		return 1;
	}
	return 0;
}

// a digit confined to one line inside a box leaves the rest of that line,
// and confined to one box inside a line it leaves the rest of the box
int Locked()
{
	for(int u=0;u<27;u++)
	{
		for(int d=0;d<9;d++)
		{
			int b=1<<d;
			int first=-1;
			int sameRow=1;
			int sameCol=1;
			int sameBox=1;
			int n=0;
			for(int k=0;k<9;k++)
			{
				int c=unitCell[u*9+k];
				if(!(cand[c]&b))continue;
				n++;
				if(first<0)first=c;
				else
				{
					if(c/9!=first/9)sameRow=0;
					if(c%9!=first%9)sameCol=0;
					if(boxOf[c]!=boxOf[first])sameBox=0;
				}
			}
			if(n<2)continue;
			int other=-1;
			if(u>=18)
			{
				if(sameRow)other=first/9;
				else if(sameCol)other=9+first%9;
			}
			else if(sameBox)other=18+boxOf[first];
			if(other<0)continue;
			int done=0;
			for(int k=0;k<9;k++)
			{
				int c=unitCell[other*9+k];
				if(cellUnit[c*3]==u||cellUnit[c*3+1]==u||cellUnit[c*3+2]==u)continue;
				done+=Elim(c,b);
			}
			if(done>0)return 1;
		}
	}
	return 0;
}

// naked and hidden subsets of size n in one unit
int ucell[9];
int ucnt=0;

int SubsetsIn(int u, int n)
{
	// naked: n cells whose candidates together are n digits
	ucnt=0;
	for(int k=0;k<9;k++)
	{
		int c=unitCell[u*9+k];
		if(lv[c]==0)
		{
			ucell[ucnt]=c;
			ucnt++;
		}
	}
	if(ucnt<=n)return 0;
	for(int s=1;s<(1<<ucnt);s++)
	{
		if(popc[s]!=n)continue;
		int m=0;
		for(int k=0;k<ucnt;k++)if(s&(1<<k))m|=cand[ucell[k]];
		if(popc[m]!=n)continue;
		int done=0;
		for(int k=0;k<ucnt;k++)
			if(!(s&(1<<k)))done+=Elim(ucell[k],m);
		if(done>0)return 1;
	}
	// hidden: n digits that fit only in the same n cells
	int place[9];     // cells (as bits of ucell) where each digit fits
	int freeD=0;
	for(int d=0;d<9;d++)
	{
		place[d]=0;
		for(int k=0;k<ucnt;k++)if(cand[ucell[k]]&(1<<d))place[d]|=1<<k;
		if(place[d]!=0)freeD|=1<<d;
	}
	for(int s=1;s<512;s++)
	{
		if(popc[s]!=n||(s&freeD)!=s)continue;
		int cells=0;
		for(int d=0;d<9;d++)if(s&(1<<d))cells|=place[d];
		if(popc[cells]!=n)continue;
		int done=0;
		for(int k=0;k<ucnt;k++)
			if(cells&(1<<k))done+=Elim(ucell[k],511&~s);
		if(done>0)return 1;
	}
	return 0;
}

int Subsets(int n)
{
	for(int u=0;u<27;u++)if(SubsetsIn(u,n))return 1;
	return 0;
}

// X-wing (n=2) and swordfish (n=3): a digit whose places in n rows lie in
// the same n columns leaves those columns elsewhere; same with rows and
// columns swapped
int Fish(int n)
{
	for(int d=0;d<9;d++)
	{
		int b=1<<d;
		for(int dir=0;dir<2;dir++)
		{
			int pos[9];
			int lines=0;
			for(int l=0;l<9;l++)
			{
				pos[l]=0;
				for(int k=0;k<9;k++)
				{
					int c=l*9+k;
					if(dir==1)c=k*9+l;
					if(cand[c]&b)pos[l]|=1<<k;
				}
				if(popc[pos[l]]>=2&&popc[pos[l]]<=n)lines|=1<<l;
			}
			for(int s=1;s<512;s++)
			{
				if(popc[s]!=n||(s&lines)!=s)continue;
				int m=0;
				for(int l=0;l<9;l++)if(s&(1<<l))m|=pos[l];
				if(popc[m]!=n)continue;
				int done=0;
				for(int l=0;l<9;l++)
				{
					if(s&(1<<l))continue;
					for(int k=0;k<9;k++)
					{
						if(!(m&(1<<k)))continue;
						int c=l*9+k;
						if(dir==1)c=k*9+l;
						done+=Elim(c,b);
					}
				}
				if(done>0)return 1;
			}
		}
	}
	return 0;
}

// XY-wing: a pivot {a,b} sees pincers {a,c} and {b,c}; whatever the pivot
// is, one pincer is c, so c leaves every cell that sees both pincers
int XYWing()
{
	for(int p=0;p<81;p++)
	{
		if(popc[cand[p]]!=2)continue;
		for(int i=0;i<20;i++)
		{
			int x=peer[p*20+i];
			int mx=cand[x];
			if(popc[mx]!=2||popc[mx&cand[p]]!=1)continue;
			int c=mx&~cand[p];
			for(int j=i+1;j<20;j++)
			{
				int y=peer[p*20+j];
				int my=cand[y];
				if(popc[my]!=2||!(my&c))continue;
				if((my&~c)!=(cand[p]&~mx))continue;
				int done=0;
				for(int k=0;k<20;k++)
				{
					int z=peer[x*20+k];
					if(z!=p&&z!=y&&Sees(z,y))done+=Elim(z,c);
				}
				if(done>0)return 1;
			}
		}
	}
	return 0;
}

// solve grid with techniques up to maxTech; returns the hardest technique
// used, or 0 when it gets stuck
int LogicSolve(int* grid, int maxTech)
{
	LSetup(grid);
	int hardest=T_BOX;
	while(nEmpty>0)
	{
		int t=0;
		if(BoxSingles())t=T_BOX;
		else if(maxTech>=T_SINGLE&&Singles())t=T_SINGLE;
		else if(maxTech>=T_LOCKED&&Locked())t=T_LOCKED;
		else if(maxTech>=T_PAIR&&Subsets(2))t=T_PAIR;
		else if(maxTech>=T_TRIPLE&&(Subsets(3)||Subsets(4)))t=T_TRIPLE;
		else if(maxTech>=T_FISH&&(Fish(2)||Fish(3)))t=T_FISH;
		else if(maxTech>=T_XYWING&&XYWing())t=T_XYWING;
		if(t==0)return 0;
		if(t>hardest)hardest=t;
	}
	return hardest;
}

// ---------------------------------------------------------------- generator
//
// A random solved grid loses clues in symmetric pairs (the grid looks the
// same turned half a turn) as long as the puzzle stays within its level:
//   1 "What is it, a new game?"       box scanning only, stops at 46 clues
//   2 "I know how to play it"         singles only, stops at 36 clues
//   3 "Sometimes it can be tricky"    needs locked candidates or pairs
//   4 "Easy to learn, hard to master" needs triples, fish or an XY-wing
//   5 "Is it even possible?"          unique, but none of the above crack it
// When the result is not hard enough for its level a new grid is tried.

#define NLEVELS 5

int maxTechOf[NLEVELS];
int minTechOf[NLEVELS];
int minCluesOf[NLEVELS];

int solution[81];
int puzzle[81];
int genTries=0;

int Allowed(int* grid, int level)
{
	if(level==4)return CountSolutions(grid)==1;
	return LogicSolve(grid,maxTechOf[level])!=0;
}

int GenerateOnce(int level)
{
	RandomSolution(solution);
	for(int i=0;i<81;i++)puzzle[i]=solution[i];
	int order[41];
	for(int i=0;i<41;i++)order[i]=i;
	for(int i=40;i>0;i--)
	{
		int j=Rnd(i+1);
		int t=order[i];
		order[i]=order[j];
		order[j]=t;
	}
	int clues=81;
	for(int k=0;k<41;k++)
	{
		int a=order[k];
		int b=80-a;
		int n=2;
		if(a==b)n=1;
		if(clues-n<minCluesOf[level])continue;
		puzzle[a]=0;
		puzzle[b]=0;
		if(Allowed(puzzle,level))clues-=n;
		else
		{
			puzzle[a]=solution[a];
			puzzle[b]=solution[b];
		}
	}
	if(level==4)return LogicSolve(puzzle,T_XYWING)==0;
	return LogicSolve(puzzle,maxTechOf[level])>=minTechOf[level];
}

void Generate(int level)
{
	genTries=0;
	while(true)
	{
		genTries++;
		if(GenerateOnce(level))return;
	}
}

void InitLevels()
{
	maxTechOf[0]=T_BOX;
	minTechOf[0]=T_BOX;
	minCluesOf[0]=46;
	maxTechOf[1]=T_SINGLE;
	minTechOf[1]=T_SINGLE;
	minCluesOf[1]=36;
	maxTechOf[2]=T_PAIR;
	minTechOf[2]=T_LOCKED;
	minCluesOf[2]=0;
	maxTechOf[3]=T_XYWING;
	minTechOf[3]=T_TRIPLE;
	minCluesOf[3]=0;
	maxTechOf[4]=T_XYWING;
	minTechOf[4]=T_XYWING;
	minCluesOf[4]=0;
}

// ---------------------------------------------------------------- game state
// ---------------------------------------------------------------- game state

char* levelName[NLEVELS]={
	"What is it, a new game?",
	"I know how to play it",
	"Sometimes it can be tricky",
	"Easy to learn, hard to master",
	"Is it even possible?"};

#define ST_NONE 0      // no game yet
#define ST_PLAY 1
#define ST_SOLVED 2

int state=ST_NONE;
int level=0;
int lastLevel=0;   // the level last chosen, offered first for a new game
int given[81];     // 1 for the clues
int cell[81];      // what the board shows, clues included
int sel=-1;        // selected cell
int help=1;        // grey out digits that break the rules

float playTime=0;  // seconds played before resumeT
float resumeT=0;
float winT=-10;

#define NUNDO 1024
int undoCell[NUNDO];
int undoOld[NUNDO];
int undoNotes[NUNDO];
int undoMove[NUNDO];
int nUndo=0;
int moveNo=0;

int notes[81];     // pencil marks, a bit per digit
int noteMode=0;    // digits make notes instead of filling the cell


int played[NLEVELS];
int solved[NLEVELS];
int best[NLEVELS];  // best time in seconds, 0 = none yet
int newBest=0;

char msg[64];
float msgT=-10;
int flashCell=-1;  // the cell that refused a digit
float flashT=-10;

void Message(char* s)
{
	int i=0;
	while(s[i]!=0&&i<63)
	{
		msg[i]=s[i];
		i++;
	}
	msg[i]=0;
	msgT=Time();
}

float Elapsed()
{
	if(state==ST_PLAY)return playTime+Time()-resumeT;
	return playTime;
}

void TimeText(float t, char* s)
{
	int n=t;
	if(n>=3600)snprintf(s,15,"%i:%02i:%02i",n/3600,n/60%60,n%60);
	else snprintf(s,15,"%i:%02i",n/60,n%60);
}

// ---------------------------------------------------------------- saving

char* SAVE_FILE="sudoku.sav";

// reads up to max numbers from a line
int LineInts(char* s, int* v, int max)
{
	int n=0;
	int i=0;
	while(s[i]!=0&&n<max)
	{
		if(s[i]>='0'&&s[i]<='9')
		{
			int x=0;
			while(s[i]>='0'&&s[i]<='9')
			{
				x=x*10+s[i]-'0';
				i++;
			}
			v[n]=x;
			n++;
		}
		else i++;
	}
	return n;
}

void GridLine(FILE* f, int* a)
{
	char s[96];
	for(int i=0;i<81;i++)
	{
		s[i]='0'+a[i];
	}
	s[81]='\n';
	s[82]=0;
	fputs(s,f);
}

void ReadGrid(char* s, int* a)
{
	for(int i=0;i<81;i++)
	{
		int v=s[i]-'0';
		if(v<0||v>9)v=0;
		a[i]=v;
	}
}

void Save()
{
	FILE* f=fopen(SAVE_FILE,"wb");
	if(f==0)return;
	char s[96];
	snprintf(s,95,"%i %i help, notes\n",help,noteMode);
	fputs(s,f);
	snprintf(s,95,"%i last level\n",lastLevel+1);
	fputs(s,f);
	for(int l=0;l<NLEVELS;l++)
	{
		snprintf(s,95,"%i %i %i level %i: played, solved, best seconds\n",played[l],solved[l],best[l],l+1);
		fputs(s,f);
	}
	if(state==ST_PLAY)
	{
		snprintf(s,95,"%i %i game: level, seconds\n",level+1,int(Elapsed()));
		fputs(s,f);
		GridLine(f,cell);
		GridLine(f,given);
		GridLine(f,solution);
		for(int i=0;i<81;i++)
		{
			snprintf(s,95,"%i ",notes[i]);
			fputs(s,f);
		}
		fputs("notes\n",f);
	}
	fclose(f);
}

void Load()
{
	help=1;
	noteMode=0;
	lastLevel=0;
	for(int l=0;l<NLEVELS;l++)
	{
		played[l]=0;
		solved[l]=0;
		best[l]=0;
	}
	FILE* f=fopen(SAVE_FILE,"rb");
	if(f==0)return;
	char s[400];
	int v[81];
	int k=0;
	int gameOk=0;
	int gl=0;
	int gt=0;
	while(true)
	{
		s[0]=0;
		fgets(s,399,f);
		if(s[0]==0)break;
		int n=LineInts(s,v,4);
		if(k==0&&n>0)help=v[0]!=0;
		if(k==0&&n>1)noteMode=v[1]!=0;
		if(k==1&&n>0&&v[0]>=1&&v[0]<=NLEVELS)lastLevel=v[0]-1;
		if(k>=2&&k<2+NLEVELS&&n>=3)
		{
			played[k-2]=v[0];
			solved[k-2]=v[1];
			best[k-2]=v[2];
		}
		if(k==2+NLEVELS&&n>=2&&v[0]>=1&&v[0]<=NLEVELS)
		{
			gameOk=1;
			gl=v[0]-1;
			gt=v[1];
		}
		if(k==3+NLEVELS)ReadGrid(s,cell);
		if(k==4+NLEVELS)ReadGrid(s,given);
		if(k==5+NLEVELS)ReadGrid(s,solution);
		if(k==6+NLEVELS&&LineInts(s,v,81)==81)
			for(int i=0;i<81;i++)notes[i]=v[i]&511;
		k++;
	}
	fclose(f);
	if(gameOk&&k>=6+NLEVELS)
	{
		level=gl;
		playTime=gt;
		resumeT=Time();
		state=ST_PLAY;
		nUndo=0;
		for(int i=0;i<81;i++)
			if(given[i])cell[i]=solution[i];
	}
}

// ---------------------------------------------------------------- rules

// is digit d already in the row, column or box of cell i? 0 no, 1 row,
// 2 column, 3 box; at tells the cell
int Clash(int i, int d, int& at)
{
	at=-1;
	if(d==0)return 0;
	for(int k=0;k<20;k++)
	{
		int j=peer[i*20+k];
		if(cell[j]==d)
		{
			at=j;
			if(j/9==i/9)return 1;
			if(j%9==i%9)return 2;
			return 3;
		}
	}
	return 0;
}

int Fits(int i, int d)
{
	int at=0;
	return Clash(i,d,at)==0;
}

int Count(int d)
{
	int n=0;
	for(int i=0;i<81;i++)if(cell[i]==d)n++;
	return n;
}

// may the player change cell i?
int Open(int i)
{
	return state==ST_PLAY&&i>=0&&given[i]==0;
}

// with HELP on, can digit d go into cell i?
int Enabled(int i, int d)
{
	if(!Open(i))return 0;
	if(d==0||!help)return 1;
	return Fits(i,d);
}

void CheckSolved()
{
	for(int i=0;i<81;i++)
	{
		if(cell[i]==0)return;
		if(!Fits(i,cell[i]))return;
	}
	playTime=Elapsed();
	state=ST_SOLVED;
	winT=Time();
	solved[level]++;
	int t=playTime;
	if(t<1)t=1;
	newBest=best[level]==0||t<best[level];
	if(newBest)best[level]=t;
	Save();
	OnSolved();
}

// every change goes on the undo stack as (cell, old digit, old notes); the
// records of one move share a move number and are undone together
void Record(int i)
{
	if(nUndo==NUNDO)
	{
		for(int k=1;k<NUNDO;k++)
		{
			undoCell[k-1]=undoCell[k];
			undoOld[k-1]=undoOld[k];
			undoNotes[k-1]=undoNotes[k];
			undoMove[k-1]=undoMove[k];
		}
		nUndo--;
	}
	undoCell[nUndo]=i;
	undoOld[nUndo]=cell[i];
	undoNotes[nUndo]=notes[i];
	undoMove[nUndo]=moveNo;
	nUndo++;
}

// a placed digit wipes the cell's notes and that digit from the notes
// of every cell it sees
void SetCell(int i, int d)
{
	moveNo++;
	Record(i);
	cell[i]=d;
	if(d!=0)
	{
		notes[i]=0;
		int b=1<<(d-1);
		for(int k=0;k<20;k++)
		{
			int j=peer[i*20+k];
			if(notes[j]&b)
			{
				Record(j);
				notes[j]&=~b;
			}
		}
	}
	Save();
	CheckSolved();
}

void SetNotes(int i, int m)
{
	moveNo++;
	Record(i);
	notes[i]=m;
	Save();
}

void Undo()
{
	if(state!=ST_PLAY||nUndo==0)return;
	int m=undoMove[nUndo-1];
	while(nUndo>0&&undoMove[nUndo-1]==m)
	{
		nUndo--;
		int i=undoCell[nUndo];
		cell[i]=undoOld[nUndo];
		notes[i]=undoNotes[nUndo];
		sel=i;     // the last one undone is the cell the move was made on
	}
	Save();
}

// with HELP on, may d go into cell i? Says why not and flashes the clash.
int Allowed(int i, int d)
{
	if(d==0||!help)return 1;
	int at=0;
	int w=Clash(i,d,at);
	if(w==0)return 1;
	char s[64];
	if(w==1)snprintf(s,63,"%i is already in this row",d);
	if(w==2)snprintf(s,63,"%i is already in this column",d);
	if(w==3)snprintf(s,63,"%i is already in this box",d);
	Message(s);
	flashCell=at;
	flashT=Time();
	return 0;
}

// put digit d (0 clears) into cell i, as the rules and HELP allow
void Enter(int i, int d)
{
	if(state!=ST_PLAY||i<0)return;
	if(given[i])
	{
		Message("That digit is a clue");
		return;
	}
	if(d==0)
	{
		// clear the digit, or the notes of an empty cell
		if(cell[i]!=0)SetCell(i,0);
		else if(notes[i]!=0)SetNotes(i,0);
		return;
	}
	if(cell[i]==d)return;
	if(!Allowed(i,d))return;
	SetCell(i,d);
}

// mark or unmark d as a pencil note of cell i
void Note(int i, int d)
{
	if(state!=ST_PLAY||i<0)return;
	if(given[i])
	{
		Message("That digit is a clue");
		return;
	}
	if(d==0)
	{
		Enter(i,0);
		return;
	}
	if(cell[i]!=0)
	{
		Message("Clear the digit to make notes");
		return;
	}
	int b=1<<(d-1);
	if(!(notes[i]&b)&&!Allowed(i,d))return;   // unmarking is always fine
	SetNotes(i,notes[i]^b);
}

// mark in every empty cell the digits its row, column and box allow;
// existing notes only lose the forbidden ones. One undoable move.
void AutoNotes()
{
	if(state!=ST_PLAY)return;
	moveNo++;
	int n=0;
	for(int i=0;i<81;i++)
	{
		if(cell[i]!=0)continue;
		int m=0;
		for(int d=1;d<=9;d++)
			if(Fits(i,d))m|=1<<(d-1);
		if(notes[i]!=0)m&=notes[i];
		if(m!=notes[i])
		{
			Record(i);
			notes[i]=m;
			n++;
		}
	}
	if(n==0)
	{
		Message("The notes are up to date");
		return;
	}
	Save();
}

// a digit from the keyboard, the panel or the popup
void Put(int i, int d)
{
	if(noteMode)Note(i,d);
	else Enter(i,d);
}

// make a puzzle of level l and start playing it
void NewPuzzle(int l)
{
	level=l;
	lastLevel=l;
	Generate(l);
	for(int i=0;i<81;i++)
	{
		cell[i]=puzzle[i];
		given[i]=puzzle[i]!=0;
		notes[i]=0;
	}
	sel=-1;
	nUndo=0;
	state=ST_PLAY;
	playTime=0;
	resumeT=Time();
	played[level]++;
	Save();
}

void SudokuInit()
{
	InitTables();
	InitLevels();
	int timeSeed=Time()*1e9;
	seed+=timeSeed;
	irand(seed);
	for(int i=0;i<81;i++)
	{
		cell[i]=0;
		given[i]=0;
		notes[i]=0;
		solution[i]=0;
	}
}

#endif // SUDOKU_CORE_H
