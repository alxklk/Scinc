// Destination passing (see dest_passing.md): a result is written straight
// into the variable it is assigned or returned to. These are the cases
// where writing it there too early would change the result; each line
// prints what it got and "ok" or "WRONG". The VM, Node and g++ print the
// same.
#include <stdio.h>

int fails=0;
void Check(int n, float got, float want)
{
	int ok=(got==want);
	if(!ok)
		fails++;
	printf("%d: %.2f %s\n", n, got, ok ? "ok" : "WRONG");
}

int g=1;
int BumpG(){ g=g+10; return g*2; }          // changes the destination itself
int Inc(int* p){ *p=*p+1; return *p*10; }    // through a pointer
int Twice(int a){ return a*2; }

struct V { float x, y; };
V Mk(float x, float y){ V r; r.x=x; r.y=y; return r; }
V Add(V a, V b){ return Mk(a.x+b.x, a.y+b.y); }
V Swapped(V a){ return Mk(a.y, a.x); }

struct P
{
	int x, y;
	P operator+(P o){ P r; r.x=x+o.x; r.y=y+o.y; return r; }
	P operator-(){ P r; r.x=-x; r.y=-y; return r; }
	P Shift(int k){ P r; r.x=y+k; r.y=x+k; return r; }
};
P MkP(int x, int y){ P r; r.x=x; r.y=y; return r; }

// return: the expression's destination is the result slot
int R1(int a){ return a>0 ? a*2 : -a; }
float R2(int a){ return a; }                 // converted: not straight
V R3(V a, V b, int c){ return c ? Add(a,b) : a; }
char R4(int a){ return a+1; }                // an int into a char
int R5(int a){ return (a=a*3, a+1); }
int R6(int a){ return ~a; }
float R7(float f){ return -f; }

// arguments: a ?: argument goes straight into its slot
int Two(int a, int b){ return a*100+b; }
float TwoF(float a, float b){ return a*10+b; }
V TwoV(V a, V b){ return Mk(a.x+b.y, a.y-b.x); }
int Last=0;
int Note(int a){ Last=a; return a+1; }       // a call inside an argument

int main()
{
	int c=1, z=0, x=5, y=7;
	x = c ? x+1 : x-1;                       // the branch reads x
	Check(1, x, 6);
	x = z ? y : x;                           // a branch that is x itself
	Check(2, x, 6);
	x = -x;  Check(3, x, -6);
	x = ~x;  Check(4, x, 5);
	x = !x;  Check(5, x, 0);
	x = 4;
	x = x + (c ? 1 : 2);                     // must not write x before +
	Check(6, x, 5);
	x = (y=3, x+y);
	Check(7, x, 8);
	x = (x=x+1, x*2);
	Check(8, x, 18);
	g = c ? BumpG() : 0;                     // BumpG changes g, then g is set
	Check(9, g, 22);
	x = 2;
	x = c ? Inc(&x) : 0;                     // x changed through a pointer first
	Check(10, x, 30);
	x = 1;
	x = x && Twice(x);                       // && writes no destination
	Check(11, x, 1);
	int a=1, b=2, d=3;
	x = 9;
	x = a<b ? (b<d ? 1 : 2) : (a<d ? 3 : -x);
	Check(12, x, 1);
	x = a>b ? 1 : (a<d ? -x : 3);
	Check(13, x, -1);
	char ch='a';
	ch = c ? ch+1 : ch-1;                    // an int, back to char
	Check(14, ch, 'b');
	ch = c ? 300 : 'q';                      // 300 into a char: 44
	Check(15, ch, 44);
	int k = c ? 1.7 : 2;                     // ?: is a double here
	Check(16, k, 1);
	float ff = c ? 3 : 4;
	Check(17, ff, 3);
	int arr[3]; arr[0]=0; arr[1]=0; arr[2]=0;
	int i=1;
	arr[i] = c ? arr[i]+5 : 0;               // a reference: through a temporary
	Check(18, arr[1], 5);
	int* pp=&y;
	*pp = c ? *pp*2 : 0;
	Check(19, y, 6);
	V v=Mk(1,2), w=Mk(10,20);
	v = c ? Add(v,w) : v;                    // struct result, v an argument
	Check(20, v.x+v.y*100, 11+2200);
	v = Swapped(v);                          // v read and written
	Check(21, v.x+v.y*100, 22+1100);
	v = z ? w : (w = Mk(5,6), Add(w,v));
	Check(22, v.x+v.y*100, 27+1700);
	P p=MkP(1,2), q=MkP(10,20);
	p = p + q;                               // a member operator on p
	Check(23, p.x+p.y*100, 11+2200);
	p = -p;
	Check(24, p.x+p.y*100, -11-2200);
	p = p.Shift(1);                          // a method on p
	Check(25, p.x+p.y*100, -21-1000);
	p = c ? q + p : p + q;
	Check(26, p.x+p.y*100, -11+1000);
	Check(27, R1(4)+R1(-3)*100, 8+300);
	Check(28, R2(7), 7);
	V r3=R3(Mk(1,1), Mk(2,3), 1);
	Check(29, r3.x+r3.y*100, 3+400);
	Check(30, R4(65), 'B');
	Check(31, R5(2), 7);
	Check(32, R6(0), -1);
	Check(33, R7(2.5), -2.5);
	int sum=0;
	for(int j=0;j<10;j++)
		sum = j%2 ? sum+j : sum-j;
	Check(34, sum, 5);
	int x2=3, y2=4;
	Check(35, Two(c ? x2 : y2, -x2), 300-3);
	Check(36, Two(-y2, c ? x2 : y2), -400+3);
	Check(37, Two(c ? x2 : y2, z ? x2 : y2), 300+4);
	Check(38, Two(c ? (z ? 1 : 2) : 3, 5), 205);
	Check(39, Two(c ? Note(x2) : y2, 1), 401);       // a call in a branch
	Check(40, Two(c ? x2 : y2, Note(7)), 300+8);     // a call after it
	Check(41, TwoF(z ? 1.5 : x2, c ? y2 : 0.25), 30+4);
	V t1=Mk(1,2), t2=Mk(5,7);
	V tv=TwoV(c ? t1 : t2, z ? t1 : t2);
	Check(42, tv.x+tv.y*100, 8-300);
	Check(43, Two(Two(c ? 1 : 2, 3), c ? 4 : 5), 10304);
	for(int j=0;j<3;j++)
		x2 = Two(j%2 ? x2 : j, 1);
	Check(44, x2, 201);
	printf("%s\n", fails ? "WRONG" : "all ok");
	return fails;
}
