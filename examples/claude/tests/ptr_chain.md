# ptr_chain

Declarations with more than one level of indirection, and `->` through a
reference.

Until 2026-12-07 a declaration could take one `*` or one `&`. Anything
deeper needed an intermediate typedef, which is why many examples have
`typedef char* pchar;` and declare `pchar* argv`. Each place that reads a
type parsed it its own way:

- **variables and struct fields** read one `*` or `&`: `int** pp;` gave
  "operator can not appear at bottommost level";
- **parameters** were read backwards from the name, so `char** argv` gave
  "Type '*' not found", and `int* a[]` and `int*& r` failed too;
- **`typedef`** kept one `*` and silently dropped the rest: `typedef int** T`
  made `T` an `int*`; `typedef int row[3]` was refused;
- **`sizeof`** took a single type name: `sizeof(char**)` failed;
- **two-dimensional arrays** (`int m[2][3]`) were refused.

Now `ParseDeclType` (`Process.h`) reads a type name, any number of `*` and
an optional `&`, and every one of those places uses it. Parameters go
through `ParseParam` (`char* argv[]` is a pointer, as in C), declarations
take any number of `[N]`, and `typedef` takes `*`s and `[N]`s. Code
generation already handled these types when they were built from typedefs.

**`->` through a reference.** `arr[i]->v`, `pp[0]->v`, `(*pp)->v` and
`a->next->v` added the field offset to the address of the pointer instead of
to the pointer: reads gave garbage and stores (`arr[i]->v=9`) wrote over
other memory, with no error. It went unnoticed because the common forms
work: a pointer variable (`p->v`), a constant index into a local or global
array (`arr[0]->v`), a field of a local struct (`b.next->v`). Now
`ASTECodeGenArrowOp` loads the pointer first when it is reached through a
reference. This was wrong with typedefs too, so older programs could have
met it.

The test prints:

    argv: 1 1
    pp: 5 5 5 5
    store through pp: 6
    returned: 6
    char**: 3 three w
    int* a[]: 13
    int*&: 7
    global int**: 3
    fields: 6 ab cd 8
    typedef: 6 9 9
    2D: 12 12 203 102
    2D sizes: 24 48 12
    cast: 6
    sizeof: 1
    ->: 4 3 4 3
    -> store: 40 30
    -> call: 80 60

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change can't compile it.

    cd examples/claude/tests
    Scinc ptr_chain.cpp
    g++ -o /tmp/pc ptr_chain.cpp && /tmp/pc

Not covered, still refused:

- declarators in parentheses: a pointer to an array `int (*p)[3]` (a
  typedef works: `typedef int Row[3]; Row* p;`) and a function pointer
  `int (*f)()`;
- `new`.

Several names in one declaration, `int a, *b;`, came later: see
`comma_decl.md`.

`sizeof` of a pointer is 4 in Scinc, 8 in a 64-bit g++ build; the test
compares sizes instead of printing them.
