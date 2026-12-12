# return_copies

Return values, and the copies the compiler removes around them (TODOFIX
#82, 2026-12-12). The cases are the ones where removing a copy could change
what a program computes.

Since that date Scinc:
- builds a returned local straight in the result slot (NRVO);
- writes a result straight into its destination;
- passes a value straight on instead of through a temporary.

Before, a struct return cost three copies (into the result slot, into a
temporary, into the variable), and a scalar one two.

The VM, `-native`, Node and g++ print `1: ... ok` to `21: ... ok`, then
`all ok`. With `-inline=0` too, so that the functions are real calls.

Run it:

    cd examples/claude/tests
    Scinc return_copies.cpp
    Scinc -inline=0 return_copies.cpp
    Scinc -js return_copies.cpp && node return_copies.cpp.js
    g++ -o return_copies return_copies.cpp && ./return_copies

What the lines check:
- **1–3**: a result assigned to the variable that was an argument
  (`q=Add(q,p)`, `p=Add(p,p)`).
- **4**: the same local returned at two `return`s, one inside an `if`.
- **5**: different things returned (an argument or a local): no NRVO.
- **6**: the returned local read back before the `return`.
- **7**: the returned local changed through a pointer to it.
- **8**: a struct with an array, filled by index.
- **9**: part of a bigger local returned (`return b.hi;`).
- **10**: recursion: each call's result slot is in its caller's frame.
- **11–12**: `return Add(Add(a,b),c);` and calls as arguments of calls.
- **13–15**: methods; a chain of methods on returned temporaries;
  `a=a.Plus(a)`, where `this` is the variable assigned to.
- **16**: a class with a destructor.
- **17–21**: `char`, `int` and `float` results, in expressions and in a
  loop.

A local with a destructor is still copied and then destroyed (16). C++
would build it in place and not destroy it; Scinc keeps its own order,
copy then destructor, because the destructor could change what is returned.
So a count of live objects differs from g++ here, and this test doesn't
print one.

`Scinc -v` prints the count: "NRVO in N functions, M copies removed".
`-rvo=0` turns it off. How it works: `ProcessCopyOpt` in the interpreter's
`Process.h`.
