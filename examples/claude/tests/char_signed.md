# char_signed

A `char` is signed, as in g++ on x86 (TODOFIX #44).

Until 2026-12-08 a `char` read as 0..255: `char c=-1` printed 255, and
since character literals were already signed (`'\xe9'` is -23), a `char`
holding `'\xe9'` didn't compare equal to it.

Now `C2I`, the only instruction that widens a `char`, sign-extends in every
backend: the VM (`GetChar` in `Interpret.h` and `ScincVM.h`), JS
(`GetChar` in `ScincCRT0.js`) and C (`CGen.h`, used by `-native`). Storing
(`I2C`) is unchanged: it keeps the low byte either way.

The test prints:

    lt
    neg
    -1 -1 0 -1.000000
    -1 -5 -3
    0
    -23 1
    -56
    -128
    -1 -128 127
    44
    -4 7

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change prints 255 for -1, and 0 for `e=='\xe9'`.

    cd examples/claude/tests
    Scinc char_signed.cpp
    g++ -w -o /tmp/cs char_signed.cpp && /tmp/cs

The program writes `0-n`: unary `-` on a `char` is an internal error
(TODOFIX #50).
