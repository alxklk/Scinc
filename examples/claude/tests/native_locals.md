# native_locals

Stack words that `Scinc -native` keeps in C locals (since 2026-12-07), and
the ones it must leave in memory.

The C backend (`CGen.h`) uses the JS backend's analysis (`JSAnalyzeFrame`
in `JSGen.h`): a stack word used only as one aligned int, or only as one
double, becomes a C local (`int iN`, `double dN`), which gcc keeps in a
register. Words whose address is taken (`&a`, arrays, `this` of a struct on
the stack), char bytes, and words copied as raw bytes stay in memory. The
locals go to memory before calls, natives, `RET` and `FIN`, and come back
after calls and natives; for a direct call only the words the callee can
reach (its arguments and result).

Each case changes a local some way the analysis must see:

- a local whose address goes to a function (`Bump(&a)`), int and double;
- an array on the stack, written by index and through a pointer;
- structs copied whole, fields read and written;
- chars next to ints;
- a loop with calls mixing ints and doubles;
- nested scopes reusing the same stack words;
- recursion, and calls through function pointers.

```
address taken: 1531
double address: 35.0000
stack array: 205
structs: 4716.5000
chars: 125
loop: 912.897339
scopes: 42
recursion: 3628800 832040
function pointers: 87
```

g++, the VM, `-native`, `-native-gcc` (with and without locals:
`SCINC_C_NOLOCALS=1`) and the JS backend under Node print the same.

    cd examples/claude/tests
    Scinc -native native_locals.cpp
    SCINC_C_NOLOCALS=1 Scinc -native native_locals.cpp
    Scinc -native-c native_locals.cpp     # writes native_locals.cpp.c

Writing this test found the `char` and `double` condition bug fixed in
`cond_types.cpp`: `while(s[n])` in `Chars()` counted past the `'\0'`.
