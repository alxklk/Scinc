# frame_align

Stack frames whose size isn't a multiple of 4 (TODOFIX #53).

A function's frame is the sum of its locals, temps and call arguments.
`char` and `unsigned char` temps are 1 byte, so the sum could be odd, e.g.
74. The VM doesn't mind, but the JS backend reads stack ints as 4-byte
words at `reg_sp>>2` (`m[sp4+k]`), which assumes `reg_sp` stays
4-aligned. With an odd frame those reads and writes hit the wrong bytes.

The old build already made such frames (a function with three `(char)`
casts got 62 bytes) but rarely broke. It showed up with `(unsigned char)`
casts in `sound/filter.cpp`, where JS printed `305463295 -1048576` for
`4660 -16`. Since 2026-12-08 `ProcessPatchFuncBody` in `Process.h` rounds
the frame up to a multiple of 4.

The test decodes 16-bit little-endian samples from a `char` buffer the way
`sound/filter.cpp` does, and mixes several `char` and `unsigned char`
casts in one function. It prints:

    4660 -16 -32768 32767 
    4660 -16
    50886 22872

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before the fix prints wrong numbers in Node only.

    cd examples/claude/tests
    Scinc frame_align.cpp
    g++ -o /tmp/fa frame_align.cpp && /tmp/fa
