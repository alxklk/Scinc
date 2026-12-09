# const_float

`const float` and `const double` as named constants, like `const int` in
`const_int.cpp` (TODOFIX #19).

Since 2026-12-09 a `const float` or `const double` whose initializer folds
to a number is a named constant: each use of the name is that number, so
expressions with it fold at compile time. `int steps=TWO_PI/H;` compiles to
one `ILDC ..., 12`, where before the two globals were divided and the
result converted at run time. A `const float` set at run time
(`const float R2=r*r;`) stays an ordinary variable.

The output is the same as before: a `const float` was already a variable
holding that value. What the test guards is the folding: constants made
from other constants (`TWO_PI=PI*2`, `FN=N`), mixed with ints, passed by
value, by `const float&` and to an `int` parameter, given to a native
(`sin(PI/2)`), and a local constant shadowing a global one.

Found on the way (TODOFIX #59): a float constant passed to an `int`
parameter (`Trunc(3.14)`) passed the double's low 32 bits, 1374389535,
instead of 3. The VM, `-native` and Node all did this.

`TWO_PI` and `THIRD` are `double` in the test: a Scinc `float` is 8 bytes
(TODOFIX #5), so a `float` of them prints more digits than in g++.

The test prints:

    3.1415926536 6.2831853072 0.5 0.25 4 0.3333333333
    2.25 5 12
    12.5664 0.25 3 1.000000
    local H 0.25, H*N 1
    R2 2.25
    sum 1.5

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc const_float.cpp
    g++ -o /tmp/cf const_float.cpp && /tmp/cf
