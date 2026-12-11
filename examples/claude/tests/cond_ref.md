# cond_ref

The conditional operator `?:` with branches that are array elements,
`*p`, struct fields or reference parameters, and with branches of
different types (TODOFIX #69).

Such a branch is a reference (`float&` for `vF[i]`). The result of `?:`
took the first branch's type, so it was a reference too: storing a
branch's value into it wrote through an address that was never set in it.
Whether that crashed depended on what the stack held there, so
`float f=vF[i]>0 ? vF[i] : 310.0;` worked alone but crashed after
`float u=vT[i]/(vLen[i]*1.0);` (segfault in the VM and `-native`, "Offset
is outside the bounds of the DataView" in Node). The result is now a
value, a copy of the branch taken.

Branches of different types are converted to a common type, as in C++:
the same type when they match, `double` when one is floating, `int`
otherwise (`char` and `unsigned char` are widened), and a pointer next to
a literal `0` gives the pointer type: `c ? vF[i] : 0`, `i<j ? 1 : 2.5`,
`c ? p : 0`. These were refused before ("Types of optionals in
conditional operator must match"). Other mismatches give "The branches of
'?:' have types 'P' and 'int', which don't convert to one type".

The condition is now tested as an `if` condition is: a `double` is
compared with 0.0 and a `char` widened first. `?:` tested 4 bytes as an
int, so `0.5 ? 1 : 2` gave 2 (the double's low half is 0) and a `char` 0
followed by other bytes counted as true. A comparison as condition is
fused with the jump (`FJNGR`), and `&&`/`||` in it work as before.

The test covers the #69 case in a loop, `int`, `char`, `double` and
struct elements and fields, `*p`, reference parameters, nested `?:`,
`?:` as an argument, an index and in a loop, mixed types, a pointer or
0, `double` and `char` conditions, `&&`/`||` in a condition, `?:` inside
an `if` condition, and that changing the result doesn't change the
element.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc cond_ref.cpp
    g++ -o /tmp/cr cond_ref.cpp && /tmp/cr
