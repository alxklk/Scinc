#include <stdio.h>
struct S5 { int a; char b; };
char retc(char c) { return c; }
int argc1(char c, int x) { return c*100+x; }
int argc2(int x, char c, int y) { return x*10000+c*100+y; }
int args5(S5 s, int y) { return s.a*1000+s.b*10+y; }
char both(char a, char b) { if(a>b) return a; return b; }
char last(const char* s, int n) { return s[n-1]; }
int main()
{
	char c7=7;
	char c4=4;
	char cx='x';
	char cy='y';
	char cC='C';
	printf("%c\n", retc(cC));
	printf("%i\n", argc1(c7, 5));
	printf("%i\n", argc2(3, c4, 5));
	S5 s; s.a=6; s.b=7;
	printf("%i\n", args5(s, 8));
	printf("%c\n", both(cx,cy));
	printf("%c%c%c\n", last("abc",1), last("abc",2), last("abc",3));
	return 0;
}
