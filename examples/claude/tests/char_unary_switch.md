# char_unary_switch

Unary `-` and `~` on a `char` (TODOFIX #50), `switch` on a `char`
(TODOFIX #48).

Until 2026-12-09 `int k=-c;` stopped with "Internal error at Process.h"
and `~c` with "~ operates only on bool/int values", because `NEG` and
`NOT` work on 4-byte ints. `switch(c)` was refused: "Only integral
expressions are supported as switch key".

Now the `char` is widened to an `int` first (`C2I`, or `UC2I` for an
`unsigned char`), as C does. So `-c` and `~c` are `int`s, and a `switch`
compares the widened key with the `case` values. `switch(3)` on a constant
works too.

The test covers `char`, `signed char` and `unsigned char` (`-u` with
`u=200` is -200, `~u` is -201), `-c` in expressions and stored back into a
`char`, a `switch` with letter cases, a negative case `case -1`,
fall-through and `default`, an `unsigned char` key with cases up to 255, an
array element, `-c` and a constant as the key.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc char_unary_switch.cpp
    g++ -o /tmp/cus char_unary_switch.cpp && /tmp/cus
