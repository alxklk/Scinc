# not_char

Logical not on a `char` and a `float` (TODOFIX #23).

Until 2026-12-08 `!` took only an `int` or a pointer: `!s[i]`, `!c` and `!f`
stopped with "! operates only on bool/int values". A `float` constant was
truncated first, so `!0.5` gave 1.

Now (unary `!` in `Process.h`) a `char` is widened with `C2I` and then
negated with `LNOT`, as a `char` condition already was (2.13). A `float` is
compared with 0 (`FEQ`), so `!f` is `f==0`. A `float` constant is tested
as a `float`.

The test prints:

    char array: 1 0 0 1
    char: 1 0 0 1
    through pointer: 1 1 0
    call: 1 0
    fields: 1 1
    float: 1 0 0 1
    constants: 0 1 0 1
    in conditions: 1 1
    if: ok
    negative char: 0

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change can't compile it.

    cd examples/claude/tests
    Scinc not_char.cpp
    g++ -o /tmp/nc not_char.cpp && /tmp/nc

Not covered: `return s[i]` from an `int` function still fails with "Type
conversion is not supported, char& to int" (TODOFIX #24).
