// Return values and the copies around them (see return_copies.md). Scinc
// builds a returned local straight in the result slot (NRVO) and drops
// copies through temporaries; these are the cases where that could go
// wrong. Each line prints what it got and "ok" or "WRONG"; the VM, Node and
// g++ print the same.
#include <stdio.h>

struct V { float x, y; };

int fails=0;
void Check(int n, float got, float want)
{
	int ok=(got==want);
	if(!ok)
		fails++;
	printf("%d: %.2f %s\n", n, got, ok ? "ok" : "WRONG");
}

V Mk(float x, float y){ V r; r.x=x; r.y=y; return r; }
V Add(V a, V b){ V r; r.x=a.x+b.x; r.y=a.y+b.y; return r; }

// the same local at two returns
V Clamp(V a)
{
	V r=a;
	if(r.x>10){ r.x=10; return r; }
	r.y=r.y*2;
	return r;
}

// different things returned: stays a copy
V Pick(int c, V a){ V r; r.x=1; r.y=2; if(c) return a; return r; }

// the result read back before the return
V Swap(V a){ V r; r.x=a.y; r.y=a.x; r.x=r.x+r.y; return r; }

// a pointer to the returned local
V ByPtr(float k){ V r; V* p=&r; p->x=k; p->y=k*3; return r; }

// a struct with an array, filled through indexes
struct A4 { int v[4]; };
A4 Fill(int k){ A4 a; for(int i=0;i<4;i++) a.v[i]=k*i; return a; }

// part of a bigger local returned
struct Box { V lo; V hi; int n; };
V HiOf(float k){ Box b; b.lo.x=0; b.lo.y=0; b.hi.x=k; b.hi.y=k+1; b.n=7; return b.hi; }

// recursion: the inner call's result slot is in the outer one's frame
V Acc(int n){ V r; if(n==0){ r.x=0; r.y=0; return r; } r=Acc(n-1); r.x=r.x+n; r.y=r.y+1; return r; }

// a returned call, and calls as arguments of calls
V Sum3(V a, V b, V c){ return Add(Add(a,b),c); }

// methods, and a method called on a returned temporary
struct P
{
	float x, y;
	P Neg(){ P r; r.x=-x; r.y=-y; return r; }
	P Plus(P o){ P r; r.x=x+o.x; r.y=y+o.y; return r; }
	float Len2(){ return x*x+y*y; }
};
P MkP(float x, float y){ P r; r.x=x; r.y=y; return r; }

// a destructor: the local is destroyed after the copy
struct D { int a; D(){ a=1; } ~D(){ a=0; } };
D MkD(int k){ D d; d.a=k; return d; }

// scalars
int Sq(int a){ int r=a*a; return r; }
float Half(float a){ float r=a; r=r/2; return r; }
char Up(char c){ char r=c; r=r+1; return r; }
int Count(int n){ int c=0; for(int i=0;i<n;i++) c=c+Sq(i); return c; }

int main()
{
	V p=Mk(1,2);
	V q=Add(p,p);
	Check(1, q.x+q.y*10, 2+40);
	q=Add(q,p);                     // the result goes where an argument came from
	Check(2, q.x+q.y*10, 3+60);
	p=Add(p,p);
	Check(3, p.x+p.y*10, 2+40);
	V c1=Clamp(Mk(20,3)); V c2=Clamp(Mk(4,3));
	Check(4, c1.x+c1.y*100+c2.x*1000+c2.y*10000, 10+300+4000+60000);
	V k1=Pick(1,p); V k2=Pick(0,p);
	Check(5, k1.x+k1.y*10+k2.x*100+k2.y*1000, 2+40+100+2000);
	V s=Swap(Mk(3,5));
	Check(6, s.x+s.y*100, 8+300);
	V b=ByPtr(4);
	Check(7, b.x+b.y*100, 4+1200);
	A4 f=Fill(5);
	Check(8, f.v[0]+f.v[1]*10+f.v[2]*100+f.v[3]*1000, 0+50+1000+15000);
	V h=HiOf(6);
	Check(9, h.x+h.y*10, 6+70);
	V ac=Acc(5);
	Check(10, ac.x+ac.y*100, 15+500);
	V t=Sum3(Mk(1,1),Mk(2,2),Mk(3,4));
	Check(11, t.x+t.y*100, 6+700);
	V n1=Add(Add(p,q),Add(q,p));
	Check(12, n1.x+n1.y*100, 10+2000);
	P a=MkP(3,4);
	P m=a.Neg();
	Check(13, m.x+m.y*100, -3-400);
	Check(14, a.Plus(MkP(1,1)).Neg().Len2(), 16+25);
	a=a.Plus(a);                    // `this` is the place assigned to
	Check(15, a.x+a.y*100, 6+800);
	D d=MkD(9);
	Check(16, d.a, 9);
	Check(17, Up('c'), 'd');
	int i=Sq(5);
	i=i+Sq(i);
	Check(18, i, 25+625);
	Check(19, Half(Half(10)), 2.5);
	Check(20, Count(10), 285);
	int w=0;
	for(int j=0;j<5;j++)
		w=Sq(w+j)%1000;
	Check(21, w, 904);
	printf("%s\n", fails ? "WRONG" : "all ok");
	return fails;
}
