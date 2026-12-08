# dup_strings

The same string literal used more than once in initializer lists of `char*`
elements:

```cpp
char* a[3]={"xx", "yy", "qq"};
char* b[3]={"xx", "zz", "yy"};
// g++: xx zz yy     Scinc before 2026-12-07: zz zz %s %s %s
```

Scinc keeps one copy of equal string literals (`strPool.AddIString`, in
`Syntaxx.h`). For a `char*` list element, `ProcessLiteral` (`Process.h`)
stored the end of the pool as the string's address and then added the
string. When an equal string was already stored nothing was added, and the
element pointed at whatever literal came next: another string of the list,
a `printf` format, the rest of the program's text. In `games/Wordy` this
broke the secret word and the word counter.

Now the element gets the address `AddIString` returns, which is the existing
copy's. Other uses of a literal (`char* s="xx";`, a literal passed to a
function) already took that address.

The test covers duplicates in one list and across lists, an escape sequence
and an empty string, `char*` fields of a struct array, and a local list.

    cd examples/claude/tests
    Scinc dup_strings.cpp
    g++ -o /tmp/ds dup_strings.cpp && /tmp/ds

g++, the VM, `-native`, `-native-gcc` and Node print the same 9
lines.
