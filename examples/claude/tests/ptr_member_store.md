# ptr_member_store

Storing an address into a struct field or array element that is reached
through an index or a pointer: `v[j].p=&pool[j*16]`, `pv->p=&x`,
`ops[i].f=&Twice`.

With optimization, an assignment lets its right side write the result
straight into the left side's location (`node1->dest` in
`ASTECodeGenAssign`, `Process.h`). When the left side is a field of an
indexed element, that location is a temporary holding the field's address.
Until 2026-12-07 the `&` operator wrote the address into it as if it were the
field, so the store copied `pool[j*16]` onto itself and `v[j].p` kept its old
value:

```
OFFS rsp[-32], rsp[-40], 0     ; rsp[-32] = address of v[j].p
IDX  rsp[-24], rsp[-28], 8     ; rsp[-24] = &pool[j*16]
MOV4 rsp[-32], rsp[-24]        ; address of v[j].p overwritten
SAR0 rsp[-32] / SAR1 rsp[-32] / MOV4 sa0[0], sa1[0]
```

Writes through such pointers then went to stray memory: in
`claude/sound/track_editor.cpp` this showed as corrupted memory and a
freeze, and the old build prints garbage characters for this test. With
`-noopt` it was right.

Now `&` and a function's address (`ASTECodeGenFuncPtr`) write into the
assignment's destination only when it is a plain variable of the right type
(`IsDestWritable`), and otherwise use a temporary that the assignment then
stores through.

    cd examples/claude/tests
    Scinc ptr_member_store.cpp
    g++ -o /tmp/pms ptr_member_store.cpp && /tmp/pms

g++, the VM, `-native`, `-native-gcc` and Node print the same 8
lines.
