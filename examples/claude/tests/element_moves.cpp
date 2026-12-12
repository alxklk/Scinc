// Element moves: an array element copied to or from a variable in one
// instruction. `x=a[i]` was `SARXn a,i,4; MOV4 x,san[0]` and is now
// `LDX4 x,a,i`; `a[i]=x` is `STX4 a,i,x`; through a pointer (`p[i]`)
// LDP/STP. Widths 1, 4 and 8 (char, int, double), the element size equal to
// the width. These checks run each form and the hazards: the destination
// is the index (`i=a[i]`), the value is the index, element to element,
// the register still needed after the copy (not fused), a field of a
// struct element (the offset folds into the base), a packed struct whose
// array is not 4-aligned (JS reads it with DataView), a string literal,
// negative indexes, a 2D array, inlined functions, loops, global, local,
// member and pointer bases. Prints the same as g++ (float variables are
// double in Scinc: double here).
//
//   cd examples/claude/tests && Scinc element_moves.cpp
//   g++ -o /tmp/em element_moves.cpp && /tmp/em
#include <stdio.h>

int fails=0;
int checks=0;

void Check(int n, double got, double want)
{
	checks++;
	if(got!=want)
	{
		fails++;
		printf("%d: %.17g, want %.17g WRONG\n", n, got, want);
	}
}

int gi[8];
double gd[6];
char gc[10];
struct Packed { char tag; int v[4]; };
Packed pk;
struct One { int v; };
One ones[5];
struct Pair { int a; int b; };
Pair pairs[4];
int grid[3][4];

struct Acc
{
	int d[6];
	double w[3];
	int Get(int i){ return d[i]; }
	void Set(int i, int v){ d[i]=v; }
	int Sum(){ int s=0; for(int i=0;i<6;i++){ int x=d[i]; s+=x; } return s; }
};

int Load(int* p, int i){ int x=p[i]; return x; }
void Store(int* p, int i, int v){ p[i]=v; }
double LoadD(double* p, int i){ double x=p[i]; return x; }
int LoadC(const char* s, int i){ char c=s[i]; return c; }
void Copy(int* dst, int* src, int n){ for(int i=0;i<n;i++) dst[i]=src[i]; }

int main()
{
	for(int i=0;i<8;i++) gi[i]=i*10+1;
	for(int i=0;i<6;i++) gd[i]=i*0.5-1;
	for(int i=0;i<10;i++) gc[i]=(char)('a'+i);
	int i=3;
	int x=gi[i];                 Check(1, x, 31);
	gi[i]=77;                    Check(2, gi[3], 77);
	double y=gd[i];              Check(3, y, 0.5);
	gd[i]=-2.25;                 Check(4, gd[3], -2.25);
	char c=gc[i];                Check(5, c, 'd');
	gc[i]='Z';                   Check(6, gc[3], 'Z');
	// the destination is the index, the value is the index
	int j=2; j=gi[j];            Check(7, j, 21);
	int k=5; gi[k]=k;            Check(8, gi[5], 5);
	// element to element
	gi[0]=gi[7];                 Check(9, gi[0], 71);
	gd[0]=gd[5];                 Check(10, gd[0], 1.5);
	int la[6]; for(int q=0;q<6;q++) la[q]=100+q;
	la[1]=gi[6];                 Check(11, la[1], 61);
	// the register still needed: read and written in one statement
	gi[2]=gi[2]+1;               Check(12, gi[2], 22);
	gi[4]+=gi[4];                Check(13, gi[4], 82);
	// fields of struct elements
	for(int q=0;q<5;q++) ones[q].v=q*q;
	int o=ones[i].v;             Check(14, o, 9);
	ones[i].v=-4;                Check(15, ones[3].v, -4);
	for(int q=0;q<4;q++){ pairs[q].a=q; pairs[q].b=q*3; }
	Check(16, pairs[i].b, 9);
	// a packed struct: the array starts at an odd address
	pk.tag='x'; for(int q=0;q<4;q++) pk.v[q]=q-7;
	int pv=pk.v[i];              Check(17, pv, -4);
	pk.v[i]=123456;              Check(18, pk.v[3], 123456);
	Check(19, pk.tag, 'x');
	// a string literal, negative indexes
	Check(20, LoadC("hello", 1), 'e');
	int* mid=&gi[4];
	int m1=mid[-1];              Check(21, m1, 77);
	mid[-2]=9;                   Check(22, gi[2], 9);
	// a 2D array
	for(int r=0;r<3;r++) for(int q=0;q<4;q++) grid[r][q]=r*10+q;
	int g=grid[2][i];            Check(23, g, 23);
	grid[1][i]=-1;               Check(24, grid[1][3], -1);
	// through pointers, inlined
	Check(25, Load(gi,7), 71);
	Store(la,5,55);              Check(26, la[5], 55);
	Check(27, LoadD(gd,4), 1);
	int cp[6]; Copy(cp,la,6);    Check(28, cp[1]*1000+cp[5], 61055);
	// members
	Acc a; for(int q=0;q<6;q++) a.d[q]=q+1;
	Check(29, a.Get(4), 5);
	a.Set(0,40);                 Check(30, a.d[0], 40);
	Check(31, a.Sum(), 40+2+3+4+5+6);
	a.w[1]=3.5; double aw=a.w[1]; Check(32, aw, 3.5);
	// in loops: sum, reverse, running copy
	int s=0; for(int q=0;q<8;q++){ int v=gi[q]; s+=v; }
	Check(33, s, 71+11+9+77+82+5+61+71);
	for(int q=0;q<3;q++){ int t=la[q]; la[q]=la[5-q]; la[5-q]=t; }
	Check(34, la[0]*1000+la[5], 55100);
	char buf[6]; for(int q=0;q<5;q++) buf[q]=gc[q+2]; buf[5]=0;
	Check(35, buf[0]*256+buf[4], 'c'*256+'g');
	Check(36, buf[1], 'Z');

	if(fails==0)
		printf("all ok (%d checks)\n", checks);
	return 0;
}
