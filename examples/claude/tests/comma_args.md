# comma_args

A comma expression in parentheses as a function argument (TODOFIX #43).

`printf("%d", (3,4))` passes one argument, 4. Until 2026-12-08 Scinc
split the argument list at that `,` as well. With the parenthesised comma in
last place the compiler hung; elsewhere the call got one argument too many
and was refused with "Function arguments don't match any overload".
`preprocessor/fm0.cpp` hung the compiler the same way: its macros expand to
calls like `MUL((2+3)*5, mul(…))`.

Two causes, both fixed:

- **Argument list flattening.** The arguments are parsed as one expression,
  `a, b, c`, and `ASTCommasToList` (`Process.h`) turns its comma nodes into
  separate arguments. Parentheses don't appear in the tree, so a comma
  written as `(b, c)` was flattened too. Now the parser marks such a comma
  node (`parenComma` in `ASTNODE`, `Syntaxx.h`) and the flattening leaves it
  alone. For this, a call through a class name, `V::Twice(…)`, now parses
  its arguments without their `( )`, as a plain call already did.
- **The hang.** `CollapseNode` (`Syntaxx.h`), which replaces a node with its
  children, set the first child's `next` instead of its `prev` when the node
  had a sibling before it. That linked the list into a cycle. In ordinary
  calls the comma node is always the first child, so this never showed.

The test prints:

    last: 4
    first: 5
    both: 20
    middle: 134
    nested: 9
    side effects: 12 6 6
    method: 106
    static: 10 6 0
    plain: 3 123
    init: 2 6

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc comma_args.cpp
    g++ -o /tmp/ca comma_args.cpp && /tmp/ca
