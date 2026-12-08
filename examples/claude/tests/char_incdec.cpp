#include <stdio.h>

struct S { char c; int n; };

char g='a';

void Bump(char& r){ r++; ++r; }

int main()
{
	char c='a';
	c++;
	printf("%c\n", c);
	++c;
	printf("%c\n", c);
	c--;
	printf("%c\n", c);
	--c;
	printf("%c\n", c);

	// value of postfix and prefix
	char d=c++;
	printf("%c %c\n", d, c);
	d=++c;
	printf("%c %c\n", d, c);
	d=c--;
	printf("%c %c\n", d, c);
	d=--c;
	printf("%c %c\n", d, c);
	int i=c++;
	printf("%d %d\n", i, c);

	// array elements, struct fields, globals, references
	char s[6]="abcde";
	for(int k=0;k<5;k++)s[k]++;
	printf("%s\n", s);
	s[0]--; --s[1]; ++s[2];
	printf("%s\n", s);
	S st; st.c='x'; st.n=7;
	st.c++; ++st.c;
	printf("%c %d\n", st.c, st.n);
	S arr[2]; arr[1].c='m'; arr[1].n=3;
	arr[1].c--;
	printf("%c %d\n", arr[1].c, arr[1].n);
	g++; ++g;
	printf("%c\n", g);
	char b='p';
	Bump(b);
	printf("%c\n", b);
	char* p=s;
	(*p)++;
	printf("%s\n", s);

	// neighbours stay untouched
	char t[3]; t[0]=10; t[1]=20; t[2]=30;
	t[1]++; t[1]++;
	printf("%d %d %d\n", t[0], t[1], t[2]);

	// in a loop and a condition
	int n=0;
	for(char x='0'; x<='9'; x++)n++;
	printf("%d\n", n);
	char z=3;
	while(z--)printf("z");
	printf("\n");
	char e=0;
	if(++e)printf("e=%d\n", e);

	// wrap-around (same for signed and unsigned char)
	char w=0;
	w--; w++;
	printf("%d\n", w);
	return 0;
}
