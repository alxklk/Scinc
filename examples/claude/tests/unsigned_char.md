# unsigned_char

`unsigned char` and `signed` (TODOFIX #49).

Until 2026-12-08 `unsigned char` was refused, except in a parameter, where
`unsigned` was ignored. Programs decoding UTF-8 wrote `#define unsigned`
for Scinc, which stopped working once `char` became signed (#44).

Now `unsigned char` is its own type (`Type::UChar`, 1 byte). The two
words become one token before parsing (`MergeTypeWords` in `Scinc.cpp`).
It is handled like `char` everywhere (`IsCharT` in `Process.h`) except
when widened to an `int`: `char` uses `C2I` (sign extension), `unsigned
char` the new `UC2I` (zero extension), in the VM, JS and C backends.
Between `char` and `unsigned char` the byte is copied. `signed char` is
`char`; `signed` before `int` is dropped, and alone it means `int`.

The test covers variables, globals, parameters (by value and by reference),
return values, casts, `++`/`--` and `+=` with wrap-around, arrays,
pointers, struct fields, a string initializer, conditions, `sizeof`, a
float constant assigned to it, and a small UTF-8 decoder using
`(unsigned char)s[i]`. It prints:

    200 -56 -56
    200 200.000000
    201 1 66
    250 -6
    200 -56
    200 -56 255
    200 44 -56
    255 254
    0
    255
    201
    45
    3
    1 128 255
    127
    511
    255 128 7
    97 98 0
    nonzero
    not
    high
    1
    41 416 20AC 
    -5 7

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change can't compile it.

    cd examples/claude/tests
    Scinc unsigned_char.cpp
    g++ -w -o /tmp/uc unsigned_char.cpp && /tmp/uc

Not covered, since they fail for every numeric type (TODOFIX #51, #52):
overloads that differ only in `char`/`unsigned char` (Scinc takes them as
the same function), and an array sized by its string initializer
(`unsigned char t[]="ab"`).
