# switch_bench

What a `switch` costs, by the position of the case taken. A switch of 256
cases (0 … 255) runs 2 million times taking case 0, then 128, then 255,
beside the same loop without the switch.

    cd examples/claude/tests
    Scinc switch_bench.cpp
    Scinc -js switch_bench.cpp          # writes switch_bench.cpp.html (and .js)
    node switch_bench.cpp.js

## Results (2026-12-04, i7-1355U)

| | VM before | VM now | Node |
|---|---|---|---|
| loop only | 13 ns | 13 ns | 33 ns |
| case 0 | 95 ns | 23 ns | 61 ns |
| case 128 | 67 ns | 26 ns | 55 ns |
| case 255 | 24 ns | 28 ns | 54–65 ns |

The VM's `SWITCH` instruction (`Interpret.h`, `LABEL(SWITCH)`) used to
compare the value with each case in turn, from the last case written back
to the first: about 0.33 ns a case. Since 2026-12-04 the compiler stores
the cases in ascending order (`ProcessSwitch` in `Process.h`), and the VM
indexes them directly when the values have no gaps (as here), or finds the
case by halving otherwise. Every case now costs the same. A repeated case
value is now a compile error ("duplicate case value"), as in C++.

The JavaScript the page runs takes about the same time for every case:
V8 compiles a dense `switch` to a jump table.

The Z80 core of `zxspectrum/` dispatches through switches of 256 cases;
with the change the emulator runs about 9% faster (4.3x to 4.7x real time
on a busy 128K BASIC loop).
