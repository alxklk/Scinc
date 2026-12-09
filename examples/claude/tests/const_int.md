# const_int

`const int` as a named constant (TODOFIX #19), and `const` in the places
where Scinc still ignores it.

Until 2026-12-09 `const` was an empty preprocessor macro, so `const int
N=4;` was an ordinary variable and `int a[N];` stopped with "Array size
must be constant". Programs used `#define N 4`.

Now `const` is dropped after preprocessing, in the token pass that also
merges `unsigned char` (`MergeTypeWords` in `Scinc.cpp`), so the parser
sees the same tokens as before. The one difference: a `const` before `int`
marks that `int` token. When such a declaration's initializer folds to a
number (`ProcessDeclarator` in `Process.h`), the variable remembers the
value, and each later use of the name is that number. Array sizes, `case`
labels and other constant expressions then accept it, and a local constant
shadows a global one as any variable does. A `const int` set at run time
(`const int R=Next(k);`) stays an ordinary variable.

Changes made along the way:

- `case` labels take constant expressions: `case N:`, `case -1:`,
  `case 'a'+1:`, `case (N+Q)*2:`. Before, only a single number was accepted.
- A constant passed to a reference parameter (`Twice(4)` for
  `int Twice(const int& x)`) went in as the address, so the function read
  0. It now goes into a temp, and the temp's address is passed.
- Assigning to a constant (`4=5;`, or `N=5;` for a named constant) is an
  error, "Assignment to a constant". It used to compile and do nothing.

`&N` of a named constant is refused ("not an lvalue"); C++ allows it.

A program with its own `#define const` (six examples do) works as before,
without named constants, and no longer gets the "macro 'const'
redefinition" warning.

The test prints:

    4 9 2 5 -4
    glob 10, sizeof 4
    grid 7, rows 4
    local N 3, loc 15
    R 6 S 10
    Twice 18 8 10
    Half 1.5 2.5
    Box 4
    constant 8 abc 3.25
    verbose
    Kind 100 200 0 300 400 500
    sum 30

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change stops at `int glob[N];`.

    cd examples/claude/tests
    Scinc const_int.cpp
    g++ -o /tmp/ci const_int.cpp && /tmp/ci
