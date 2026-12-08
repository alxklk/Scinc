# char_incdec

`++` and `--` on a `char` (TODOFIX #46).

Until 2026-12-08 `c++`, `++c`, `c--` and `--c` on a `char` stopped with
"Unimplemented user-def increment/decrement postfix operator ++" (or
prefix). Programs wrote `c += 1` instead.

Now (`++`/`--` in `Process.h`) the `char` is widened into an `int` temp with
`C2I`, the temp is incremented or decremented with `INC`/`DEC` (which work on
4-byte ints), and `I2C` stores it back, so the neighbouring bytes stay as
they were. A postfix whose value is used first copies the old `char` into a
temp. This is done for plain variables, globals, array elements, struct
fields, `char&` parameters and `(*p)++`.

The test prints:

    b
    c
    b
    a
    a b
    c c
    c b
    a a
    97 98
    bcdef
    abeef
    z 7
    l 3
    c
    r
    bbeef
    10 22 30
    10
    zzz
    e=1
    0

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change can't compile it.

    cd examples/claude/tests
    Scinc char_incdec.cpp
    g++ -o /tmp/ci char_incdec.cpp && /tmp/ci

Not covered: overflow past 127. When this test was written a Scinc `char`
was unsigned and `char c=127; c++;` gave 128; since `char` became signed
(TODOFIX #44, `char_signed.cpp`) it gives -128, as in g++.
