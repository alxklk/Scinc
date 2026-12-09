# enum

`enum` in the C way (TODOFIX #21): the enumerators are `int` constants and
the enum's name is an `int` type.

Until 2026-12-09 `enum` stopped with "'enum' was not recognized as defined
ID, keyword or operator", and programs used `#define` lists.

Now the token pass `ExpandEnums` (`Scinc.cpp`, before `MergeTypeWords`)
rewrites an enum into declarations the compiler already has:

    enum Color { RED, GREEN=5, BLUE } c;

becomes

    typedef int Color; const int RED=0; const int GREEN=5;
    const int BLUE=GREEN+1; Color c;

The enumerators are then named constants (TODOFIX #19, `const_int.cpp`):
usable as array sizes and `case` labels, folded into expressions. A later
`enum Color c;` becomes `Color c;`. An anonymous enum gets no typedef
(`enum {A,B} x;` declares `x` as `int`). The underlying type in
`enum Bits : char {...}` is ignored.

Unlike C++, an enum is not a type of its own: an `int` converts to it
without a cast, and functions can't be overloaded on it.

Not supported: scoped enums (`enum class E {...}`, `E::A`) stop with
"'enum' was not recognized"; an enum declared inside a struct or class
stops with "data or function member definition unfinished" (TODOFIX #63).

The test covers a named enum with explicit and implicit values, an
anonymous one, values made from other enumerators, a trailing comma,
declarators after the body, an underlying type, an enumerator as an array
size, `enum Color` as a parameter, return value, struct member and array
element type, `switch` on it, and a local enum. It prints:

    0 5 6 7
    0 1 2 3 4
    1 4 16 -1
    1 0 1 2 6
    red green blue red 
    counts 10 30, size 4
    pixel blue 2
    local 11 12 11
    sum 11, sizeof 4

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc enum.cpp
    g++ -o /tmp/en enum.cpp && /tmp/en
