# ctor_dtor

Constructors and destructors (TODOFIX #62): when they run.

Until 2026-12-10 a class with `P(){...}` or `~P(){...}` stopped with "data
or function member definition unfinished".

A constructor runs where an object is declared: `P p;`, `P p(1,2);`, and
`P p={1,2};` (with a constructor, the list is its arguments). It is chosen
like an overloaded function, default arguments included. `P p=q;` copies
`q`, as before, without a constructor. A destructor runs when the object
goes out of scope: at the end of its block, and on `return`, `break` and
`continue` for the objects they leave, the last declared first. Globals are
constructed before `main` and destroyed after it returns. A parameter
passed by value is destroyed when its function returns.

A constructor can have a member initializer list, `Box(int a): w(a),
first(10) {...}`. The fields are initialized in declaration order, not list
order, as in C++; a field of a class with a constructor gets it called
with the arguments. A field left out of the list, or a field of a class
without a constructor of its own, is still constructed and destroyed when
its class has a constructor or destructor. So is each element of an
array of objects.

The test logs each constructor and destructor call for: objects in a
block; overloaded constructors with default arguments; `={7,8}`; a member
initializer list given out of order; a class without a constructor whose
fields have one; an array of objects; a member array; objects inside
`for` and `while` bodies left by `continue`, `break` and the loop's end; a
`for` initializer object; an object in a `switch` case; `return` from
inside a loop; globals; a parameter passed by value; and a pointer, which
constructs nothing.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc ctor_dtor.cpp
    g++ -o /tmp/cd ctor_dtor.cpp && /tmp/cd
