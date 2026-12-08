# cond_jump

Conditions of `if`, `while` and `for` that end in a comparison compile to
one compare-and-jump instruction (since 2026-12-06). Before, a comparison
stored 0 or 1 in a temporary and `JMPZ` tested it:

    LS   t, i, N          ; t = i < N
    JMPZ exit, t          ; leave the loop if t is 0

now:

    JGE  exit, i, N       ; leave the loop if i >= N

The int forms (`JLS JGR JLE JGE JEQ JNE`) jump if the comparison holds; the
compiler uses the opposite of the condition's comparison. The float forms
(`FJNLS FJNGR FJNLE FJNGE FJNEQ FJNNE`) jump if the comparison does *not*
hold, so a NaN goes the same way as before (`!(a<b)` is not `a>=b` for NaN).

This test prints values that depend on which way each comparison went:

    int if: 915
    float if: 915
    loops: 41 1.00 0.00
    and or: 222
    ternary, assigned: 3334
    operands: 3132
    break continue: 147 22
    nested: 29
    no comparison: 6

Run it:

    cd examples/claude/tests
    Scinc cond_jump.cpp
    Scinc -asm cond_jump.cpp           # the code, in cond_jump.cpp.asm
    Scinc -js cond_jump.cpp && node cond_jump.cpp.js
    g++ -o cond_jump cond_jump.cpp && ./cond_jump

All five print the lines above, and so did the build before the change.

What each line checks:
- **int if**, **float if**: all six comparisons of each type, true and
  false, with and without `else`.
- **loops**: `for` and `while` ending on each kind of comparison, int and
  float.
- **and or**: `&&` and `||`. Their code jumps to the end of the condition, so
  the last comparison there can't take the jump's place, and the condition
  keeps `JMPZ`.
- **ternary, assigned**: a comparison after a `?:` (fused), a `?:` whose
  branches are comparisons (not fused), and `if(c=k<3)`, where the
  comparison writes a variable (not fused).
- **operands**: array elements, pointers, struct members, a call.
- **break continue**, **nested**: jumps around the fused ones.
- **no comparison**: `while(z)` and `if(!s)` keep `JMPZ`.

The timings are in `../perf_suite/report_cond_jump.md`.
