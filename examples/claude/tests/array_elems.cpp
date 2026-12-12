// Array elements: `LEA t,X; IDX t,i,k; SARn t` (and `MOV4 t,p` for an array
// through a pointer) is now one instruction, SARXn X,i,k (SARPn p,i,k), and
// a second load of the same element in straight code goes. These checks are
// the cases where that must NOT happen, or must still give the right value:
// the index or the pointer changed in between (directly, through a pointer,
// by a call), several elements in one expression, element sizes 1..24, 2D
// arrays, arrays in structs, through this, through references, ?:, loops.
// Prints the same as g++ (float variables are double in Scinc: double here).
//
//   cd examples/claude/tests && Scinc array_elems.cpp
//   g++ -o /tmp/ae array_elems.cpp && /tmp/ae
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

int g[8];
int gi;

struct P3 { double x; double y; double z; };
struct Digits
{
	int n;
	int d[12];
	// fixed.h style: the same element three times, then the next one
	void Add(int i, int v)
	{
		d[i]+=v;
		int carry=d[i]/10;
		d[i]=d[i]%10;
		d[i+1]+=carry;
	}
	// an element of another object's array next to one of this: the base
	// register is loaded again before the element's load (placed early)
	int Mul(const Digits& o, int i, int j){ return d[i]*o.d[j]; }
	int Mix(const Digits& o, int i, int j){ return o.d[j]+o.n*d[i]-o.d[i]*d[j]; }
	int Sum()
	{
		int s=0;
		for(int i=0;i<12;i++) s+=d[i]*(i+1);
		return s;
	}
};

int Bump(){ g[gi]+=100; gi++; return 1; }

// the index changes through a pointer between two reads of a[i]
int ThroughPtr(int* a)
{
	int i=1;
	int* pi=&i;
	int x=a[i];
	*pi=3;
	int y=a[i];
	return x*100+y;
}

// the pointer itself changes through a pointer to it
int PtrPtr(int* p, int* q)
{
	int** pp=&p;
	int x=p[1];
	*pp=q;
	int y=p[1];
	return x*100+y;
}

// a call between two reads of the same element
int AcrossCall()
{
	gi=2;
	int x=g[2];
	Bump();
	int y=g[2];
	return y-x;
}

// a write to one element through another pointer between two reads
int Alias(int* a, int* b)
{
	int x=a[1];
	b[1]=50;
	int y=a[1];
	return x*100+y;
}

// the element read, written and read in one statement
int Rotate(int* a, int n)
{
	int s=0;
	for(int i=0;i+1<n;i++)
	{
		int t=a[i];
		a[i]=a[i+1];
		a[i+1]=t;
		s+=a[i]*(i+1);
	}
	return s;
}

double SumP3(P3* p, int n)
{
	double s=0;
	for(int i=0;i<n;i++) s+=p[i].x+2*p[i].y+3*p[i].z;
	return s;
}

int Count(const char* s, char c)
{
	int k=0;
	for(int i=0;s[i];i++) if(s[i]==c) k++;
	return k;
}

int ByRef(Digits& r, int i)
{
	r.d[i]=r.d[i]+r.d[i+1];
	return r.d[i];
}

struct Node { int k; int v[4]; };

int main()
{
	int a[10];
	for(int i=0;i<10;i++) a[i]=i*i;
	Check(1, ThroughPtr(a), 1*100+9);
	int b[10];
	for(int i=0;i<10;i++) b[i]=100+i;
	Check(2, PtrPtr(a,b), 1*100+101);
	for(int i=0;i<8;i++) g[i]=i;
	Check(3, AcrossCall(), 100);
	Check(4, Alias(a,a), 1*100+50);
	Check(5, a[1], 50);
	a[1]=1;
	Check(6, Alias(a,b), 1*100+1);
	Check(7, b[1], 50);
	b[1]=101;

	// several elements in one expression, index computed in between
	int s=0;
	for(int i=0;i<10;i++) s+=a[i]*b[9-i]+a[(i*7)&7];
	int ws=0;
	for(int i=0;i<10;i++) ws+=(i*i)*(100+9-i)+((i*7)&7)*((i*7)&7);
	Check(8, s, ws);

	// a[i] in place, the index changing in the statement after
	int c[6]={5,6,7,8,9,10};
	int i=2;
	c[i]+=c[i+1];
	i++;
	c[i]+=c[i-1];
	Check(9, c[2], 15);
	Check(10, c[3], 23);
	Check(11, Rotate(c,6), 191); // as g++
	int rs=0; for(int k=0;k<6;k++) rs+=c[k]*(k+1);
	Check(12, rs, 6*1+15*2+23*3+9*4+10*5+5*6);

	// struct elements (24 bytes), chars (1 byte)
	P3 pts[4];
	for(int k=0;k<4;k++){ pts[k].x=k; pts[k].y=k*0.5; pts[k].z=k*0.25; }
	Check(13, SumP3(pts,4), 6+2*3+3*1.5);
	Check(14, Count("abracadabra",'a'), 5);

	// 2D
	int m[3][4];
	for(int r=0;r<3;r++) for(int q=0;q<4;q++) m[r][q]=r*10+q;
	int ms=0;
	for(int r=0;r<3;r++) for(int q=0;q<4;q++) ms+=m[r][q]*m[2-r][3-q];
	int wm=0;
	for(int r=0;r<3;r++) for(int q=0;q<4;q++) wm+=(r*10+q)*((2-r)*10+3-q);
	Check(15, ms, wm);

	// member arrays: through this, through a reference
	Digits dg;
	dg.n=12;
	for(int k=0;k<12;k++) dg.d[k]=0;
	dg.Add(3,57);
	dg.Add(3,48);
	Check(16, dg.d[3], 5);
	Check(17, dg.d[4], 10);
	Check(18, dg.Sum(), 5*4+10*5);
	Check(19, ByRef(dg,3), 15);
	Check(20, dg.d[3], 15);

	// an index read through a pointer; an array behind a pointer field
	Node nd; nd.k=2; for(int k=0;k<4;k++) nd.v[k]=k+1;
	Node* np=&nd;
	int vals[5]={10,20,30,40,50};
	int x=vals[np->k];
	np->k=4;
	int y=vals[np->k];
	Check(21, x*100+y, 30*100+50);
	Check(22, np->v[1]+np->v[np->k-1], 2+4);

	// ?: choosing the element; a negative index through a pointer
	int* mid=&vals[2];
	Check(23, (x>0?vals[1]:vals[3])+mid[-1]+mid[1], 20+20+40);

	// a write to the index between two reads, in a loop with break
	int found=-1;
	for(int k=0;k<5;k++)
	{
		if(vals[k]==40){ found=k; break; }
	}
	Check(24, found, 3);

	// a string literal indexed directly (its address is fixed: SARX on it)
	int dsum=0;
	for(int k=0;k<8;k++) dsum+=("31415926"[k]-'0')*("27182818"[7-k]-'0');
	Check(25, dsum, 3*8+1*1+4*8+1*2+5*8+9*1+2*7+6*2);

	Digits d2;
	d2.n=3;
	for(int k=0;k<12;k++) d2.d[k]=k+1;
	for(int k=0;k<12;k++) dg.d[k]=10*k;
	int mm=0;
	for(int k=0;k<11;k++) mm+=dg.Mul(d2,k,11-k)+d2.Mul(dg,11-k,k);
	int wmm=0;
	for(int k=0;k<11;k++) wmm+=10*k*(12-k)+(12-k)*10*k;
	Check(26, mm, wmm);
	Check(27, dg.Mix(d2,2,5), 6+3*20-3*50);

	if(fails==0)
		printf("all ok (%d checks)\n", checks);
	return 0;
}
