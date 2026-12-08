# comma_decl

Several names in one declaration (TODOFIX #18).

Until 2026-12-08 a declaration took one name: `int a, b;` gave "Unknown
variable 'b'" in a function, and in a struct "data or function member
definition unfinished". Every name needed its own declaration.

Now `ProcessTypedVarDeclaration` (`Process.h`) reads the type name once,
splits the rest at the `,`s outside brackets, and hands each part to
`ProcessDeclarator`, which reads its `*`s and `&`, the name, the array sizes
and the initializer, as one declaration did before. As in C, the `*`s, `&`
and sizes belong to each name: in `int* q, n;` only `q` is a pointer. The
names are declared left to right, so an initializer can use the names before
it: `int u=10, v=u*2;`. It works for locals, globals, struct fields and the
first part of a `for`: `for(int i=0, j=10; i<j; i++, j--)`.

The test prints:

    locals: 1 2 3
    globals: 0 2 2 3
    mixed: 6 6 9 6
    star per name: 3 4
    calls: 3 7
    chain: 10 20 30
    fields: 1 2 1.5 1.5 1
    fields2: 1 hi z 4 5
    for: 30
    other types: 1.5 3 a xyz

g++, the VM, `-native`, `-native-gcc` and Node print the same. The build
before this change can't compile it.

    cd examples/claude/tests
    Scinc comma_decl.cpp
    g++ -o /tmp/cd comma_decl.cpp && /tmp/cd

Malformed lists give an error at the bad name: `int a, ;` and `int a, 5;`
give "Error in declaration", `int a=1, a=2;` "Variable already defined".

A comma expression in parentheses as a function argument, `Add(s,(3,4))`,
made the compiler hang, with or without this change (TODOFIX #43, fixed
later the same day: `comma_args.md`); the test avoids it.
