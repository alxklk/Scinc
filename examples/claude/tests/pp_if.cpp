#include <stdio.h>

#define LEVEL 3
#define ON 1
#define OFF 0
#define TWICE(x) ((x)*2)
#define EMPTY

int main(){
#if LEVEL > 2
	printf("level>2\n");
#else
	printf("level<=2\n");
#endif

#if LEVEL == 1
	printf("one\n");
#elif LEVEL == 2
	printf("two\n");
#elif LEVEL == 3
	printf("three\n");
#elif LEVEL >= 3
	printf("not reached: an earlier #elif was taken\n");
#else
	printf("other\n");
#endif

#if OFF
	printf("off\n");
#elif ON && !OFF
	printf("on\n");
#endif

#if defined(ON) && defined OFF && !defined(MISSING)
	printf("defined ok\n");
#endif

#if MISSING
	printf("missing is 1?\n");
#else
	printf("missing is 0\n");
#endif

#if TWICE(LEVEL) == 6 && (LEVEL << 2) == 12 && (7 % 4) == 3 && -LEVEL < 0
	printf("arith ok\n");
#endif

#if (1 ? 10 : 20) == 10 && (0x10 | 1) == 17 && (6 & 3) == 2 && (5 ^ 1) == 4 && ~0 == -1
	printf("ops ok\n");
#endif

#if 'A' == 65 && 100000L * 100000L > 0 && 10U > 1
	printf("literals ok\n");
#endif

#if 0
	this is not compiled at all ( {
#if LEVEL
	nested inside a false block
#else
	nor this
#endif
#elif 1
	printf("elif after false 0\n");
#endif

#if ON
#  if OFF
	printf("inner off\n");
#  elif LEVEL > 1
	printf("inner elif\n");
#  endif
#else
#  if 1
	printf("outer false, inner true: not taken\n");
#  endif
#endif

#ifdef LEVEL
#if LEVEL < 5
	printf("ifdef + if\n");
#endif
#endif

#if 0 || 0 && 1
	printf("precedence wrong\n");
#else
	printf("&& before ||\n");
#endif
	return 0;
}
