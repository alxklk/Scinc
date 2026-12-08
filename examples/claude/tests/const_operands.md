# const_operands

When the second operand of an instruction is a number literal, the VM uses a
form with the constant inside the instruction (since 2026-12-06). Before, the
literal was read from the constant pool in memory:

    SHR  t, i, glob[24]       ; glob[24] holds 3
    JGE  exit, i, glob[28]    ; glob[28] holds 100000000

now:

    SHRC t, i, 3
    JGEC exit, i, 100000000

The forms are `ADDC SUBC MULC DIVC MODC ANDC SHRC`, `FMULC FDIVC` and the
compare-and-jumps `JLSC JGRC JLEC JGEC JEQC JNEC`. A pass over the finished
code (`ProcessConstOperands` in `Process.h`) replaces one instruction by one,
so no jump moves.
- `ADD`, `MUL`, `AND` and `FMUL` with the literal first get their operands
  swapped: `7*x` becomes `MULC t, x, 7`. `7-x` and `7/x` keep reading the
  pool.
- A float literal goes into the instruction only if a 32-bit float holds it
  exactly: `0.5`, `4.0`, `-2.5`, `1e10` do, `0.999` and `0.1` don't.
- Only for the VM: the JS generator writes pool constants as literals
  already.

This test prints the results of each form with constants on both sides,
negative and largest constants, division and remainder by negative
constants, shifts of negative numbers, floats that fit and that don't, every
compare-and-jump, and loops with constant limits:

    7 -7 0 0 0 0 0
    7 7 0 0
    ...
    -3:101 -2:101 -1:165 0:165 1:165 2:165 3:156 4:170 5:170 6:170
    loops: 1373
    1383 7

Run it:

    cd examples/claude/tests
    Scinc const_operands.cpp
    Scinc -asm const_operands.cpp        # the code, in const_operands.cpp.asm
    Scinc -js const_operands.cpp && node const_operands.cpp.js
    g++ -o const_operands const_operands.cpp && ./const_operands

All five print the same 37 lines, and so did the build before the change.
`x+2147483647` overflows for positive `x`, which C leaves undefined; g++ and
Scinc both wrap.

How often constants are read from the pool, and why these forms were
chosen: `../perf_suite/report_const_operands.md`.
