# overload_types

Overloads that differ only in parameter types (TODOFIX #51).

Until 2026-12-10 a second function with the same name and the same number
of parameters was refused: `int F(double)` after `int F(int)` gave
"Function already defined". Overloads with different numbers of parameters
already worked.

Now a definition is a second definition only when its parameter types are
exactly those of an earlier one. A call chooses among the overloads its
arguments convert to: the one that needs the least conversion wins. Per
argument, the same type counts 0, `char` or `unsigned char` to `int` counts
1 and any other conversion 2. On a tie the overload declared first is
chosen (g++ reports such a call as ambiguous). A character literal such as
`'a'` counts as a `char`, as in C++.

The test covers `int`, `double`, `char` and `unsigned char` overloads with
variables, literals and expressions; overloads declared before `main` and
defined after it; two parameters in swapped order; a `char` going to `int`
rather than `double`; `int*`, `char*` and `double*` overloads with arrays
and `&ia[1]`; `int&` and `double&`; overloaded member functions, one called
with `'a'`; overloads calling each other; and a recursive call inside an overload, which has to reach that overload itself and not the one declared before it.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

`float` and `double` are the same type in Scinc (#5), so `F(float)` next to
`F(double)` is still "Function already defined".

    cd examples/claude/tests
    Scinc overload_types.cpp
    g++ -o /tmp/ot overload_types.cpp && /tmp/ot
