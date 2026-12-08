# cond_types

`if`, `while` and `for` conditions that are a `double` or a `char`.

The VM's conditional jump (`JMPZ`) tests 4 bytes as an int. Until
2026-12-07 the compiler used it for every condition, so:

- **a `double` condition** read only the low half of the double: `if(0.5)`
  was false, and `while(h)` could stop or run at the wrong value;
- **a `char` condition** read the char and the 3 bytes after it: the `'\0'`
  of a char array didn't stop `while(s[n])` when bytes after it weren't 0,
  and `while(c)` on a char variable could loop forever.

`while(s[n])` on a char array element used to fail with "Internal error:
command not jump"; from the fused compare-and-jump (`a413724`) until this fix
it compiled to the same wrong 4-byte test.

Now `EmitJumpIfFalse` (`Process.h`, used by `if`, `while` and `for`)
compares a double with 0.0 (`FJNNE`, so NaN is true, as in C) and widens a
char to an int (`C2I`) before the jump. `!`, `&&` and `||` already did this.

The test fills the stack with non-zero words before each case, so stale
bytes show:

    char array: 220
    char variable: 1010
    double: 300040101

g++, the VM, `-native`, `-native-gcc` and the JS backend under
Node print the same. Before the fix the VM printed `14631`, `1611` and `0`.

    cd examples/claude/tests
    Scinc cond_types.cpp
    g++ -o /tmp/ct cond_types.cpp && /tmp/ct

Not covered: halving a double down to 0 takes 1023 steps in Scinc and 1075
in g++. Scinc is built with `-ffast-math`, which makes the CPU flush
subnormal numbers to 0 for the whole process; the test avoids them.
