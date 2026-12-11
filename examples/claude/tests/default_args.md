# default_args

Default argument values (TODOFIX #71).

Until 2026-12-10 `int F(int a, int b=2)` stopped with "Error in parameter
declaration".

Now a parameter can have a default value, which must be a constant
expression: a number, a character, a string for a `char*` parameter, `0`
for a pointer, a named constant or enumerator, or an expression of these
(`c=N*10`). It is evaluated once, when the function is declared, and a call
that leaves the parameter out passes that value. As in C++, every
parameter after one with a default needs a default too, and the defaults
go either in the declaration or in the definition, not both.

The test covers `int`, `double`, `char`, `unsigned char`, a string, a null
pointer, a negative number, a named constant, an enumerator, `2.7` for an
`int` (2) and a `const int&` parameter; calls with every number of
arguments; a `void` function; defaults in a declaration before `main` with
the definition after it; an overload chosen by the number of arguments
(`G(3)` goes to `G(int, int b=1)`, `G(2.5)` to `G(double)`); recursion
leaving out the default; and member functions.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

Not supported: a default that isn't a constant, such as a global variable
(`int F(int a=g)` is valid C++); Scinc reports "Default argument must be a
constant".

    cd examples/claude/tests
    Scinc default_args.cpp
    g++ -o /tmp/da default_args.cpp && /tmp/da
