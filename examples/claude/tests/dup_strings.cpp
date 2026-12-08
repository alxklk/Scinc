// dup_strings.cpp - the same string literal used more than once in
// initializer lists of char* elements. Scinc keeps one copy of equal
// literals; until 2026-12-07 a list element whose text was already stored
// got the address where the next new literal would go instead of the
// existing copy, so it showed another string (or a printf format). See
// dup_strings.md.
//
//   cd examples/claude/tests && Scinc dup_strings.cpp
//   g++ -o /tmp/ds dup_strings.cpp && /tmp/ds

#include <stdio.h>

char* a[3]={"xx", "yy", "qq"};
char* b[3]={"xx", "zz", "yy"};
char* same[4]={"rep", "rep", "other", "rep"};
char* withEscapes[3]={"tab\there", "", "tab\there"};

struct Item
{
	char* name;
	int value;
	char* unit;
};

Item items[3]={{"apple", 3, "kg"}, {"pear", 5, "kg"}, {"apple", 7, "pcs"}};


int main()
{
	printf("a: %s %s %s\n", a[0], a[1], a[2]);
	printf("b: %s %s %s\n", b[0], b[1], b[2]);
	printf("same: %s %s %s %s\n", same[0], same[1], same[2], same[3]);
	printf("escapes: [%s] [%s] [%s]\n", withEscapes[0], withEscapes[1], withEscapes[2]);
	for(int i=0;i<3;i++)
		printf("item: %s %d %s\n", items[i].name, items[i].value, items[i].unit);
	char* local[4]={"yy", "local", "xx", "local"};
	printf("local: %s %s %s %s\n", local[0], local[1], local[2], local[3]);
	char* used="zz";
	printf("literal: %s %s %s\n", "qq", "local", used);
	return 0;
}
