// The rules of claude/go (go.h) without a window: captures, suicide, ko,
// area scoring with dead stones, and the computer's play in a few
// positions, at a fixed number of simulations, so the VM and Node print the
// same.
//   Scinc go_rules.cpp
#include <stdio.h>
#include "../go/go.h"

int bad=0;

void Name(int p)
{
	if(p==PASS)
	{
		printf("pass");
		return;
	}
	int c=ColOf(p);
	int ch='A'+c;
	if(c>=8)ch++;
	printf("%c%d",ch,N-RowOf(p));
}

// a position: n rows of n characters, X black, O white, . empty
void Setup(int n, char* rows, int toMove)
{
	SetSize(n);
	for(int r=0;r<n;r++)
	{
		for(int c=0;c<n;c++)
		{
			int ch=rows[r*n+c];
			int p=Pt(r,c);
			if(ch=='X')
			{
				side=BLACK;
				Play(p);
			}
			if(ch=='O')
			{
				side=WHITE;
				Play(p);
			}
		}
	}
	side=toMove;
	ko=0;
	passes=0;
	caps[1]=0;
	caps[2]=0;
	lastMove=PASS;
	ClearDead();
}

void Show()
{
	for(int r=0;r<N;r++)
	{
		printf("    ");
		for(int c=0;c<N;c++)
		{
			int v=bd[Pt(r,c)];
			if(v==BLACK)printf("X");
			else if(v==WHITE)printf("O");
			else printf(".");
		}
		printf("\n");
	}
}

void Expect(char* what, int got, int want)
{
	char* ok="ok";
	if(got!=want)
	{
		ok="WRONG";
		bad++;
	}
	printf("  %s: %d (expected %d) %s\n",what,got,want,ok);
}

void Computer(char* what, int sims)
{
	fixedSims=sims;
	seed=1234567;
	int m=Think();
	printf("  %s: ",what);
	if(m<0)printf("resigns");
	else Name(m);
	printf(" (%d simulations, %d%% for it)\n",sims,int(winRate*100+0.5));
}

int main()
{
	printf("Capture: White plays D3 and takes the black stone:\n");
	Setup(5,
		"....."
		"..O.."
		".OX.."
		"..O.."
		".....",WHITE);
	Play(Pt(2,3));
	Show();
	Expect("stones White took",caps[WHITE],1);
	Expect("C3 empty",bd[Pt(2,2)],EMPTY);

	printf("A string of two, taken together: White plays D4:\n");
	Setup(5,
		".OO.."
		"OXX.."
		".OO.."
		"....."
		".....",WHITE);
	Play(Pt(1,3));
	Show();
	Expect("stones White took",caps[WHITE],2);

	printf("Suicide:\n");
	Setup(5,
		".O..."
		"O...."
		"....."
		"....."
		".....",BLACK);
	Expect("Black at A5, surrounded, takes nothing: legal?",Legal(Pt(0,0),BLACK),0);
	Setup(5,
		".OX.."
		"OX..."
		"X...."
		"....."
		".....",BLACK);
	Expect("Black at A5 takes B5 and A4 (each had A5 as its last liberty): legal?",Legal(Pt(0,0),BLACK),1);
	Play(Pt(0,0));
	Expect("stones Black took",caps[BLACK],2);

	printf("Ko:\n");
	Setup(5,
		".XO.."
		"XO.O."
		".XO.."
		"....."
		".....",BLACK);
	Show();
	Play(Pt(1,2));
	printf("  Black C4 takes B4:\n");
	Show();
	Expect("ko point is B4",ko,Pt(1,1));
	Expect("White may take back at B4 at once",Legal(Pt(1,1),WHITE),0);
	Play(Pt(4,4));
	Play(Pt(4,0));
	Expect("after a move each elsewhere, White may take back",Legal(Pt(1,1),WHITE),1);
	Play(Pt(1,1));
	Expect("and does: stones White took",caps[WHITE],1);
	Expect("now Black may not take back at C4 at once",Legal(Pt(1,2),BLACK),0);

	printf("Eyes (the playouts never fill their own):\n");
	Setup(5,
		".X.O."
		"XX.OO"
		"....."
		"....."
		".....",BLACK);
	Expect("A5 is a black eye",IsEye(Pt(0,0),BLACK),1);
	Expect("E5 is a white eye",IsEye(Pt(0,4),WHITE),1);
	Expect("C5 is nobody's eye",IsEye(Pt(0,2),BLACK),0);

	printf("Area scoring, komi %.1f:\n",komi);
	Setup(5,
		".XO.X"
		".XO.."
		".XO.O"
		".XO.."
		".XO..",BLACK);
	Show();
	AreaScore();
	printf("  the black stone E5 counted alive: Black %d, White %d\n",scB,scW);
	Expect("Black: 6 stones + 5 points",scB,11);
	Expect("White: 6 stones, its empty points touch E5 and count for nobody",scW,6);
	GuessDead();
	Expect("the playouts find E5 dead",dead[Pt(0,4)],1);
	Expect("and no other stone",dead[Pt(0,1)]+dead[Pt(0,2)]+dead[Pt(2,4)],0);
	AreaScore();
	printf("  with E5 dead: Black %d, White %d + %.1f\n",scB,scW,komi);
	Expect("Black",scB,10);
	Expect("White: 6 stones + 9 points, E5 included",scW,15);
	ToggleDead(Pt(0,4));
	Expect("clicked alive again",dead[Pt(0,4)],0);

	printf("The computer, 9x9:\n");
	Setup(9,
		"........."
		"........."
		"..XXX...."
		".XOOOX..."
		"..XX....."
		"........."
		"........."
		"........."
		".........",BLACK);
	Computer("Black takes the three white stones in atari (E5)",2000);
	Setup(9,
		"........."
		"........."
		"..XXX...."
		".XOOOX..."
		"..XX....."
		"........."
		"........."
		"........."
		".........",WHITE);
	Computer("White to move there extends at E5 (but F5 still takes them)",2000);
	Setup(9,
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O....",BLACK);
	Play(PASS);
	Computer("Black passed; the board is settled and White is ahead, so White",2000);
	Setup(9,
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O...."
		"..X.O....",BLACK);
	Computer("Black to move on the same board, far behind: plays on",2000);

	if(bad==0)printf("all as expected\n");
	else printf("%d WRONG\n",bad);
	return 0;
}
