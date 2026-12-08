# globals_zero

Globals without an initializer start as 0, as in C and C++.

Until 2026-12-07 the VM filled all of its memory with `0x12` bytes, globals
included (`PrepareConstsAndGlobals` in `Interpret.h`). An uninitialised `int`
read 303174162 (`0x12121212`), a pointer `0x12121212` and a `double` a tiny
number such as `1.24979e-221`. Small programs often saw 0 by luck of layout,
which hid the problem. It crashed `claude/opengl/ophiura_flurry.cpp`.

Now the constants and globals area is zeroed before the startup code sets
the initialised globals. The stack above it keeps the `0x12` fill, so a
read of an unset local still shows up. The JS runtime does the same:
`SC_Start` (`ScincCRT0.js`) zeroes `[0, start_rsp)`, and `WriteJS`
(`Scinc.cpp`) writes only the non-zero runs of that area into the page.

The test reads scalars, a char array, a 100000-int array, a double array,
an array of structs, and the global after an initialised one:

    scalars: 0 0 0
    text: []
    arrays: big[0]=0 big[99999]=0 grid[4095]=0
    non-zero elements: 0
    zeroed structs: 10 of 10
    initialised: 7, after it: 0
    counter: 10

g++, the VM, `-native`, `-native-gcc` and the JS backend under
Node print the same. Before the fix the VM printed `big[99999]=303174162`,
`non-zero elements: 103071`, `zeroed structs: 0 of 10` and
`after it: 303174162`.

    cd examples/claude/tests
    Scinc globals_zero.cpp
    g++ -o /tmp/gz globals_zero.cpp && /tmp/gz
