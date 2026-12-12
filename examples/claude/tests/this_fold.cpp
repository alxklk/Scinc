// this folding (see this_fold.md): when a small method is inlined, the
// compiler replaces this[N] by the object's own place and drops the
// IAM/NOTME pair around the body. These are the cases where that could go
// wrong; each line prints what it got and "ok" or "WRONG". The VM, Node and
// g++ print the same.
#include <stdio.h>
#include <math.h>

int fails=0;
void Check(int n, float got, float want)
{
	int ok=(got==want);
	if(!ok)
		fails++;
	printf("%d: %.2f %s\n", n, got, ok ? "ok" : "WRONG");
}

struct V
{
	float x, y;
	V Add(V o){ V r; r.x=x+o.x; r.y=y+o.y; return r; }
	V operator*(float k){ V r; r.x=x*k; r.y=y*k; return r; }
	void Scale(float k){ x=x*k; y=y*k; }             // writes through this
	float Sum(){ return x+y; }
	void Swap(){ float t=x; x=y; y=t; }
	V& Self(){ return *this; }                         // the address of *this
	int Is(V* p){ return this==p; }                    // the address of the object (THAT)
	float Clamp(float lo){ return x<lo ? lo : x; }     // a jump inside the body
	void Spin(int n){ for(int i=0;i<n;i++) x=x+1; }    // a loop inside
	float Len(){ return sqrt(x*x+y*y); }               // a native call inside
	void Show(){ printf("V(%.1f,%.1f)\n", x, y); x=x+1; }  // a native, then this[] again
};

struct Box
{
	V a, b;
	float Width(){ return b.x-a.x; }                  // members' fields
	float Inner(){ return b.Sum()-a.Sum(); }           // methods on members
	void Grow(){ a.Scale(2); b.Scale(3); }
};

float Ext(float f){ return f*10; }
struct W
{
	float v;
	float Called(){ return Ext(v); }                   // a call: not folded
};

V gv;                                                  // a global object
Box gb;

V Mk(float x, float y){ V r; r.x=x; r.y=y; return r; }

int main()
{
	V a=Mk(1,2), b=Mk(10,20);
	V c=a.Add(b);
	Check(1, c.x+c.y*100, 11+2200);
	c=c*2;
	Check(2, c.x+c.y*100, 22+4400);
	a.Scale(3);
	Check(3, a.x+a.y*100, 3+600);
	Check(4, a.Sum(), 9);
	a.Swap();
	Check(5, a.x+a.y*100, 6+300);
	a=a.Add(a);                                        // the object is the argument too
	Check(6, a.x+a.y*100, 12+600);
	Check(7, a.Is(&a)+a.Is(&b)*10, 1);
	V& r=a.Self();
	r.x=99;
	Check(8, a.x, 99);
	Check(9, b.Clamp(15)+b.Clamp(5)*100, 15+1000);
	b.Spin(5);
	Check(10, b.x, 15);
	V d=a.Add(b).Add(c);                               // chained
	Check(11, d.x+d.y*100, 99+15+22+(6+20+44)*100);

	Box bx; bx.a=Mk(1,1); bx.b=Mk(4,6);
	Check(12, bx.Width(), 3);
	Check(13, bx.Inner(), 10-2);
	bx.Grow();
	Check(14, bx.a.x+bx.b.y*100, 2+1800);

	gv=Mk(5,6);
	gv.Scale(2);
	Check(15, gv.x+gv.y*100, 10+1200);
	Check(16, gv.Is(&gv), 1);
	gb.a=Mk(1,2); gb.b=Mk(7,9);
	gb.Grow();
	Check(17, gb.Width(), 21-2);

	V arr[3];
	for(int i=0;i<3;i++){ arr[i]=Mk(i,i*2); arr[i].Scale(10); }
	Check(18, arr[1].x+arr[2].y*100, 10+4000);         // through an index: not folded
	V* p=&b;
	p->Scale(2);
	Check(19, b.x+b.y*100, 30+4000);                   // through a pointer: not folded

	W w; w.v=4;
	Check(20, w.Called(), 40);

	float s=0;
	V m=Mk(1,1);
	for(int i=0;i<4;i++)
	{
		m.Scale(2);
		s=s+m.Sum();
	}
	Check(21, s, 4+8+16+32);
	V e=Mk(3,4);
	Check(22, e.Len(), 5);
	e.Show();
	Check(23, e.x, 4);
	gv.Show();
	Check(24, gv.x, 11);
	printf("%s\n", fails ? "WRONG" : "all ok");
	return fails;
}
