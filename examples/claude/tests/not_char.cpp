// not_char.cpp - logical not on a char and a float: !s[i], !c, !f.
// Until 2026-12-08 they stopped with "! operates only on bool/int values",
// and !0.5 gave 1. See not_char.md.
//
//   cd examples/claude/tests && Scinc not_char.cpp
//   g++ -o /tmp/nc not_char.cpp && /tmp/nc

#include <stdio.h>
char gc='x';
char Get(char* s, int i){ return s[i]; }
struct S { char c; float f; };
int main()
{
	char s[4];
	s[0]=0; s[1]='a'; s[2]=0;
	int i=1;
	char c=0, d='q';
	printf("char array: %d %d %d %d\n", !s[0], !s[1], !s[i], !s[i+1]);
	printf("char: %d %d %d %d\n", !c, !d, !gc, !!d);
	char* p=s;
	printf("through pointer: %d %d %d\n", !p[0], !*p, !p[1]);
	printf("call: %d %d\n", !Get(s,0), !Get(s,1));
	S st; st.c=0; st.f=0.0;
	printf("fields: %d %d\n", !st.c, !st.f);
	float f=0.0, g=-2.5, h=0.25;
	printf("float: %d %d %d %d\n", !f, !g, !h, !(g+2.5));
	printf("constants: %d %d %d %d\n", !0.5, !0.0, !'a', !'\0');
	int n=0;
	while(!s[n+1]==0) n++;
	printf("in conditions: %d %d\n", n, (!s[0]&&!c)?1:0);
	if(!s[2]) printf("if: ok\n");
	char neg=-1;
	printf("negative char: %d\n", !neg);
	return 0;
}
