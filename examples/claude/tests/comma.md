# comma

The comma operator: `a, b` does `a`, then `b`, and its value is `b`'s.

Before the fix (2026-12-06), Scinc compiled both sides of a comma but gave
it no value:
- `v=(u++, u)` left `v` at 0, with no message;
- a comma of three parts (`a, b, c`, which is `(a, b), c`) stopped the
  compiler with "Internal error 'Unattributed AST node'", since the inner
  comma had no value.

Two-part commas whose value isn't used, as in `for(...; i++, j--)`, already
worked.

The VM, Node and g++ print:

    6 4 3 3 5 1 10 15 2.50 7 21 30 15

Run it:

    cd examples/claude/tests
    Scinc comma.cpp
    Scinc -js comma.cpp && node comma.cpp.js
    g++ -o comma comma.cpp && ./comma

The left sides are compiled as values nobody reads (see `unused_values.md`):
`u++` in `(u++, u)` is a plain increment, with no copy.

Still not supported: a comma inside parentheses in a call, `f((a++, a))`.
The call's arguments are split at every comma, so this is two arguments.
The test passes such a value through a variable instead.
