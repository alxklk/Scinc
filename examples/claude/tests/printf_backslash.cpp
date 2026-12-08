// printf_backslash.cpp - backslashes printed by printf and fprintf. Until
// 2026-12-07 both took a backslash in their formatted output as an escape
// again, so "back\\slash" printed "backslash" and "x\\ny" printed two lines.
// See printf_backslash.md.
//
//   cd examples/claude/tests && Scinc printf_backslash.cpp
//   g++ -o /tmp/pb printf_backslash.cpp && /tmp/pb

#include <stdio.h>

int main()
{
	char* s="a\\b";
	int n=0;
	while(s[n]!=0)
		n++;
	printf("literal: length %d, codes %d %d %d\n", n, s[0], s[1], s[2]);
	printf("1: back\\slash\n");
	printf("2: %s\n", "c:\\dir/file");
	printf("3: %s\n", s);
	printf("4: x\\ny\n");
	printf("5: \\\\ two\n");
	printf("6: \\t \\\" \\0 end\n");
	printf("7: %c%c%c\n", '\\', 'n', '!');
	printf("8: tab\tnewline next\n");
	printf("9: 100%% %d%%\n", 5);
	fprintf(stdout, "10: fprintf back\\slash %s\n", s);
	fprintf(stdout, "11: fprintf x\\ny\n");
	char buf[64];
	snprintf(buf, 64, "12: snprintf %s\\%d", s, 7);
	puts(buf);
	puts("13: puts back\\slash");
	return 0;
}
