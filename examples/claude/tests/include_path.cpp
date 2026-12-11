// #include lookup (TODOFIX #78): a "name" is looked for in the folder of the
// file holding the #include, as in C, so this test works from any folder:
//   Scinc include_path.cpp
//   Scinc claude/tests/include_path.cpp          (from examples/)
//   Scinc -DWITH_I -I include_path/sub include_path.cpp
#include <stdio.h>
#include "stdio.h"                 // a standard header in quotes is <stdio.h>
#include "include_path/ip_a.h"     // includes "ip_b.h" and "sub/ip_c.h" from its folder
#include "include_path/sub/../ip_b.h"   // the same file again: its guard skips it

#ifdef WITH_I
#include <ip_c.h>                  // found through -I; guarded, so nothing new
#define HOW "-I"
#else
#define HOW "plain"
#endif

int main()
{
	printf("A=%d B=%d C=%d\n", A, B, C);
	printf("sum %d\n", Sum3());
	printf("b included %d time(s)\n", B_COUNT);
	printf("build %s\n", HOW);
	return 0;
}
