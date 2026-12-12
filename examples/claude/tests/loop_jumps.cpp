// Loop back jumps: `JMP top` where top is the loop's integer exit test
// (`Jcc exit, a, b`, exit right after the JMP) is now the inverted test
// jumping into the body, `J!cc top+1, a, b`: one instruction fewer every
// turn. These checks run every kind of exit test (each comparison, with a
// constant or a variable, either side, `while(x)` / `while(!x)`, a field
// through a pointer), and the loop shapes around it: nested, `continue`,
// `break`, a loop that runs 0 times, 1 time, a `while(1)` left by
// `break`, a condition changed in the body, float tests (stay). Scinc has
// no `do`/`while`.
// Prints the same as g++ (float variables are double in Scinc: double here).
//
//   cd examples/claude/tests && Scinc loop_jumps.cpp
//   g++ -o /tmp/lj loop_jumps.cpp && /tmp/lj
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

struct Box { int n; int v[8]; };
int g;

int CountUp(int a, int b){ int k=0; for(int i=a;i<b;i++) k++; return k; }
int CountUpLE(int a, int b){ int k=0; for(int i=a;i<=b;i++) k++; return k; }
int CountDown(int a, int b){ int k=0; for(int i=a;i>b;i--) k++; return k; }
int CountDownGE(int a, int b){ int k=0; for(int i=a;i>=b;i--) k++; return k; }
int UntilEq(int a, int b){ int k=0; while(a!=b){ a++; k++; } return k; }
int WhileEq(int a, int b){ int k=0; while(a==b){ a++; k++; } return k; }
int ConstLeft(int n){ int k=0; int i=0; while(10>i){ i+=n; k++; } return k; }
int WhileX(int x){ int k=0; while(x){ x>>=1; k++; } return k; }
int WhileNotX(int x){ int k=0; while(!x){ x=k+1; k++; } return k; }
int ByPtr(Box* b){ int s=0; int i=0; while(i<b->n){ s+=b->v[i]; i++; } return s; }
int Nested(int n){ int s=0; for(int i=0;i<n;i++) for(int j=0;j<i;j++) s+=i*j; return s; }
int Skip(int n){ int s=0; for(int i=0;i<n;i++){ if(i%3==0) continue; s+=i; } return s; }
int Stop(int n){ int s=0; for(int i=0;i<n;i++){ if(i*i>n) break; s+=i; } return s; }
int Forever(int n){ int k=0; while(1){ k++; if(k>=n) break; } return k; }
int FirstThenTest(int n){ int k=0; k++; while(k<n) k++; return k; }
int Changed(int n){ int k=0; for(int i=0;i<n;i++){ n-=1; k++; } return k; }
int ByGlobal(){ int k=0; g=0; while(g<7){ g+=2; k++; } return k; }
double FloatLoop(double a, double b){ int k=0; while(a<b){ a+=0.5; k++; } return k; }
int Chars(const char* s){ int k=0; while(*s){ s++; k++; } return k; }

int main()
{
	Check(1, CountUp(0,10), 10);
	Check(2, CountUp(5,5), 0);
	Check(3, CountUp(5,6), 1);
	Check(4, CountUpLE(-3,3), 7);
	Check(5, CountDown(10,0), 10);
	Check(6, CountDownGE(3,-3), 7);
	Check(7, UntilEq(-5,5), 10);
	Check(8, WhileEq(4,4), 1);
	Check(9, ConstLeft(3), 4);
	Check(10, WhileX(1000), 10);
	Check(11, WhileNotX(0), 1);
	Check(12, WhileNotX(5), 0);
	Box b; b.n=5; for(int i=0;i<8;i++) b.v[i]=i*i;
	Check(13, ByPtr(&b), 0+1+4+9+16);
	Check(14, Nested(6), 85);
	Check(15, Skip(10), 1+2+4+5+7+8);
	Check(16, Stop(50), 0+1+2+3+4+5+6+7);
	Check(17, Forever(9), 9);
	Check(18, FirstThenTest(0), 1);
	Check(19, FirstThenTest(4), 4);
	Check(20, Changed(10), 5);
	Check(21, ByGlobal(), 4);
	Check(22, FloatLoop(0,3), 6);
	Check(23, Chars("hello, world"), 12);
	// loops in main, the inlined ones too
	int t=0;
	for(int i=0;i<100;i++) t+=CountUp(0,i&7);
	Check(24, t, 342);
	int u=0, i=0;
	while(i<20){ i+=3; if(i==9) continue; u+=i; }
	Check(25, u, 3+6+12+15+18+21);

	if(fails==0)
		printf("all ok (%d checks)\n", checks);
	return 0;
}
