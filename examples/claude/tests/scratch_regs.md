# scratch_regs: fields through pointers and references

`scratch_regs.cpp` checks reads and writes of fields through pointers and
references, in the cases where stage 2's scratch register rewrites
(2026-12-12, `OPTIMIZATIONS.md`, "Scratch registers") must hold back or
still give the right value. 22 checks; prints `all ok (22 checks)`, as g++
does.

```
cd examples/claude/tests && Scinc scratch_regs.cpp
g++ -o /tmp/sr scratch_regs.cpp && /tmp/sr
```

| checks | case |
|---|---|
| 1–7 | `operator+(const V&)`, `Dot`, `Sum` on locals, through a pointer, on a global; inlined, the reference parameter becomes the argument itself |
| 8–10 | `Alias(V& a, V& b)`: `a.x` read, `b.x` written, `a.x` read again; with both references to one object the second read sees 100 |
| 11–12 | a call between two reads of `p->v`: the pointer is loaded again after it |
| 13–16 | a list walk; a pointer re-pointed between two reads; a write then a read through it |
| 17 | `?:` choosing the pointer |
| 18–20 | a method swapping two fields through a reference; `ru.x=ru.x+ru.y` |
| 21–22 | array elements through a pointer in a loop; one element through two pointers |

## The rewrites, as compiled here

- `Bump(Node* n){ n->v=n->v+1; ... }` loaded the same pointer into two
  registers (`OFFS`, `OFFS`, `SAR0`, `SAR1`); now `SAR0 rsp[-20]`,
  `ADDC sa0[0], sa0[0], 1`, and `return n->v` reads `sa0[0]` again.
- `AcrossCall`: `p->v` before and after `Bump(p)`: the second read loads
  `p` again (`SAR2 rsp[-28]`) instead of trusting the register across the
  call.
- `Alias(t,b)` inlined in `main` (which has no plain frame: the inlined
  `Check` keeps its `ADDSP`): reads `t` and writes `b` directly
  (`MOV8 rsp[0], rsp[-220]`, `FLDC rsp[-304], 100`,
  `FADD rsp[-8], rsp[0], rsp[-220]`); `Alias(s,s)` reads and writes the
  same place, so the second read sees 100 without any special case. The two
  `LEA`s of the arguments stay there.

## Results

VM (default, `-inline=0`, `-rvo=0`, both), `-native` and Node: all ok. The
old compiler is right too. `Scinc -v` prints
`scratch registers: 56 OFFS folded, 18 reloads removed, 24 loads made direct`
for this file.
