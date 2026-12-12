// Fields through pointers and references: the loads of the scratch
// registers (SAR0..SAR2) that stage 2 now simplifies. `OFFS t,p,k; SARn t`
// becomes `SARn p` with the offset in the use; a second load of the same
// pointer goes; after inlining, a reference to a known variable is read
// directly. These checks are the cases where that must NOT happen, or must
// still give the right value: writes through another pointer in between,
// calls in between, loops, pointers that change, ?:, lists.
// Prints the same as g++ (float variables are double in Scinc: double here).
//
//   cd examples/claude/tests && Scinc scratch_regs.cpp
//   g++ -o /tmp/sr scratch_regs.cpp && /tmp/sr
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

struct V
{
	double x;
	double y;
	V operator+(const V& r){V s; s.x=x+r.x; s.y=y+r.y; return s;}
	double Dot(const V& r){return x*r.x+y*r.y;}
};

struct Node
{
	int v;
	Node* next;
};

V gv;

double Sum(const V& a, const V& b){return a.x+a.y+b.x+b.y;}

// a write through another reference between two reads of the same one
double Alias(V& a, V& b)
{
	double s=a.x;
	b.x=100;
	return s+a.x;
}

int calls=0;
int Bump(Node* n){calls++; n->v=n->v+1; return n->v;}

// a call between two reads through the same pointer
int AcrossCall(Node* p)
{
	int s=p->v;
	Bump(p);
	return s+p->v;
}

// the pointer changes between two reads
int Walk(Node* p)
{
	int s=0;
	while(p)
	{
		s=s*10+p->v;
		p=p->next;
	}
	return s;
}

void Swap(V& a)
{
	double t=a.x;
	a.x=a.y;
	a.y=t;
}

int main()
{
	V a; a.x=1; a.y=2;
	V b; b.x=10; b.y=20;
	V c=a+b;
	Check(1, c.x, 11);
	Check(2, c.y, 22);
	V* p=&b;
	V d=a+*p;
	Check(3, d.x+d.y, 33);
	gv.x=5; gv.y=7;
	V e=a+gv;
	Check(4, e.x*e.y, 54);
	Check(5, a.Dot(b), 50);
	Check(6, Sum(a,b), 33);
	Check(7, Sum(a,a), 6);
	// the same object through both references
	V s; s.x=3; s.y=4;
	Check(8, Alias(s,s), 103);
	V t; t.x=3; t.y=4;
	Check(9, Alias(t,b), 6);
	Check(10, b.x, 100);
	// calls between reads
	Node n3; n3.v=3; n3.next=0;
	Node n2; n2.v=2; n2.next=&n3;
	Node n1; n1.v=1; n1.next=&n2;
	Check(11, AcrossCall(&n1), 3);
	Check(12, n1.v, 2);
	Check(13, Walk(&n1), 223);
	// a pointer that is re-pointed between two reads
	Node* q=&n1;
	int r1=q->v;
	q=q->next;
	int r2=q->v;
	Check(14, r1*10+r2, 22);
	// a write through the pointer, then a read through it
	q->v=q->v*7;
	Check(15, n2.v, 14);
	Check(16, q->next->v, 3);
	// ?: choosing the pointer
	Node* w=(r1>1) ? &n3 : &n2;
	Check(17, w->v, 3);
	// a reference that is written and read
	V u; u.x=8; u.y=9;
	Swap(u);
	Check(18, u.x*10+u.y, 98);
	V& ru=u;
	ru.x=ru.x+ru.y;
	ru.y=ru.x-ru.y;
	Check(19, u.x, 17);
	Check(20, u.y, 9);
	// array of structs through a pointer, in a loop
	V arr[4];
	for(int i=0;i<4;i++){arr[i].x=i; arr[i].y=i*i;}
	double tot=0;
	for(int i=0;i<4;i++)
	{
		V* e2=&arr[i];
		tot=tot+e2->x*10+e2->y;
	}
	Check(21, tot, 74);
	// one element through two pointers
	V* pa=&arr[2];
	V* pb=&arr[2];
	pa->x=50;
	Check(22, pb->x+pa->y, 54);
	if(fails==0)
		printf("all ok (%d checks)\n", checks);
	return fails;
}
