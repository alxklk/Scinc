# cond_jumps

`&&` and `||` at the top of an `if`, `while` or `for` condition
(TODOFIX #66).

Both always short-circuited: the right operand runs only when the left one
doesn't decide. But a condition with them was compiled as a value: each
operand became 0 or 1 (`GR t,a,0` + `LAND r,t,t`), then `JMPZ r`, and the
final value was tested once more. So `if(a>0 && b>0)` took 6 instructions
where the nested `if(a>0) if(b>0)` took 2 compare-and-jumps, and a loop
with `&&` ran about 1.75 times as long.

Since 2026-12-09 such a condition is compiled to jumps, as C compilers do
(`ASTECodeGenCondRoot` and `CondJumps` in `Process.h`). Each operand jumps
out when it decides the result; a comparison computed last becomes the
jump itself. `if(a>0 && b>0)` is now `JLEC a,0` + `JLEC b,0`, the same code
as the nested `if`. Conditions whose operands include a literal, as in
`if(0 && x)`, are compiled the old way, so `if` and `while` still see them
as constant.

The test checks, against g++:
- a null-pointer guard `p && *p==3`;
- `&&`, `||`, mixed and nested with parentheses, `!`, over all signs of
  three ints, counting the calls each condition makes;
- `double` and `char` operands;
- `while` and `for` conditions;
- `0 && ...` and `1 || ...`;
- side effects in the skipped operand (`k++ > 0 && k++ > 0`).

g++, the VM, `-native`, `-native-gcc` and Node print the same.

Not covered: NaN. The VM is built with `-ffast-math` (#4), so a NaN tests
as false there, before and after this change.

    cd examples/claude/tests
    Scinc cond_jumps.cpp
    g++ -o /tmp/cj cond_jumps.cpp && /tmp/cj
