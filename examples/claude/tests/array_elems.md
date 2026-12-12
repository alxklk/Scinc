# array_elems: array elements in one instruction

`array_elems.cpp` checks array element reads and writes in the cases where
stage 2's element rewrites (2026-12-12, `OPTIMIZATIONS.md`, "Array
elements") must hold back or still give the right value. `a[i]` used to be
`LEA t,a; IDX t,i,4; SARn t`; now it is `SARXn a,i,4` (`SARPn p,i,4`
through a pointer), and a second load of the same element in straight code
goes. 27 checks; prints `all ok (27 checks)`, as g++ does.

```
cd examples/claude/tests && Scinc array_elems.cpp
g++ -o /tmp/ae array_elems.cpp && /tmp/ae
```

| checks | case |
|---|---|
| 1 | `ThroughPtr`: the index changes through a pointer between two reads of `a[i]` |
| 2 | `PtrPtr`: the array pointer changes through a pointer to it |
| 3 | `AcrossCall`: a call writes the element between two reads |
| 4–7 | `Alias(a,a)`, `Alias(a,b)`: a write to `b[1]` between two reads of `a[1]` |
| 8 | several elements and a computed index in one expression |
| 9–12 | `c[i]+=c[i+1]; i++; c[i]+=c[i-1]`; `Rotate`: swaps through a temporary |
| 13–14 | 24-byte struct elements; `char` elements (size 1) |
| 15 | a 2D array |
| 16–20 | `Digits::Add` (fixed.h style, `d[i]` three times, then `d[i+1]`) through `this`; `ByRef` through a reference |
| 21–22 | an index read through a pointer (`vals[np->k]`) that then changes; an array in a struct behind a pointer |
| 23 | `?:` choosing the element; a negative index through a pointer |
| 24 | a loop with `break` |
| 25 | string literals indexed directly (`"31415926"[k]`) |
| 26–27 | `Digits::Mul`, `Mix`: an element of another object's array (`o.d[j]`, base on a register loaded again before the element's load: placed early), mixed with `this`'s |

## As compiled here

- `ThroughPtr`, `PtrPtr`, `Alias`: the second read loads the element again
  (`SARP1 rsp[-32], rsp[-24], 4` twice, with the write between).
- `Digits::Add`: `SARX0 this[4], rsp[-28], 4`, then `ADD`, `DIVC`, `MODC`
  all on `sa0[0]`; `d[i+1]` is a second `SARX0`.
- `Digits::Mul` (`-inline=0`): `SAR1 rsp[-32]; SARX2 sa1[4], rsp[-40], 4;
  SARX1 this[4], rsp[-36], 4; MUL rsp[-28], sa1[0], sa2[0]`.
- `main` keeps the `ADDSP` of the inlined `Check` bodies, so it has no
  plain frame: the rewrites run there under the stricter rules.

## Results

VM (default, `-inline=0`, `-rvo=0`), `-native` and Node: all ok; the old
compiler too. `Scinc -v`:
`scratch registers: 22 OFFS folded, 20 reloads removed, 6 loads made direct, 72 array elements in one instruction`.
