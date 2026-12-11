// A dynlink library is looked for next to the file with its declaration
// (TODOFIX #79): term.h declares term_dl's functions and term_dl.so is next
// to it in ../tui, so no TERM_DL path is needed, from any folder:
//   Scinc dynlib_path.cpp
//   Scinc claude/tests/dynlib_path.cpp     (from examples/)
// Build ../tui/term_dl.so first (../tui/build_so.sh). 'Scinc -js' embeds
// ../tui/term_dl.js the same way.
#include <stdio.h>
#include "../tui/term.h"

int main()
{
	int t0=term_ms();
	int t1=term_ms();
	printf("term_ms works: %d\n", (t0>=0)&&(t1>=t0));
	printf("year after 2000: %d\n", term_time(3)>2000);
	return 0;
}
