# ctor_temp

Constructors and destructors defined outside the class, and temporaries
built by a constructor (TODOFIX #62).

`P::P(int a): x(a) {...}` and `P::~P() {...}` define the constructor and
destructor declared in the class, as for other member functions.

`P(1,2)` in an expression is a temporary built by the constructor:
`Vec p=Vec(1,2);`, `q=Vec(3,4);`, `return Vec(x,y);`, an argument
`Len(Vec(3,4))`, a call on it `Rect(6,7).Area()`. Scinc doesn't call the
destructor of such a temporary, and it destroys a local object that is
returned by value (g++ leaves both out when it builds the object in place,
which it does for `Vec p=Vec(1,2);` and `return Vec(x,y);`). The test
avoids depending on this.

The test covers constructors and a destructor defined outside the class,
one with an initializer list; temporaries as initializers, in an
assignment, as arguments, as a return value and with a method called on
them; a class whose fields are objects built from its initializer list;
and globals initialized by a temporary and by a constructor with
arguments.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc ctor_temp.cpp
    g++ -o /tmp/ct ctor_temp.cpp && /tmp/ct
