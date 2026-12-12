# this_value

`this` used as a value: compared (`this==p`), stored (`Node* q=this`,
`n->next=this`), returned (`return this`), passed (`Depth(this)`), or as a
branch of `?:`.

Before the fix (2026-12-12, TODOFIX #86), Scinc read the object's first
field instead of its address, with no message, in the VM, with `-native`
and in JS. Its token is `this[0]`, which is right for `this->x` (the field
at offset 0) but not for the pointer itself. In this test the old compiler
stores the field `v` as `next`, and `Depth` then follows it and crashes.

Now a `this` whose value is used gets its address from `THAT`, as `*this`
already did. `this->x`, `this->M()` and `*this` are compiled as before.
None of the examples used a bare `this`, so none changes.

The VM (with and without inlining and copy removal), `-native`, Node and
g++ print `1: ... ok` to `21: ... ok`, then `all ok`.

Run it:

    cd examples/claude/tests
    Scinc this_value.cpp
    Scinc -js this_value.cpp && node this_value.cpp.js
    g++ -o this_value this_value.cpp && ./this_value

When the method is inlined into a caller whose object is a local or a
global, the `THAT` becomes `LEA` of the object and the `IAM`/`NOTME` pair
goes (see `this_fold.md`).
