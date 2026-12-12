# int_const_float: int literals next to a float

`int_const_float.cpp` checks arithmetic and compares that mix a float
(double) with an int literal: `f*10+7`, `g-1`, `f+=2`, `f>10`, `1-f`,
`10/f`, `while(y<100)`, `3*x-1` in an inlined function, a named `const int`,
literals at the limits of `int`. 22 checks; prints `all ok (22 checks)`,
as g++ does.

```
cd examples/claude/tests && Scinc int_const_float.cpp
g++ -o /tmp/icf int_const_float.cpp && /tmp/icf
```

## What changed (2026-12-12)

Such a literal used to be converted at run time, each time:

```
I2F rsp[-132], glob[92]        ; glob[92]=10
FMUL rsp[-124], rsp[-224], rsp[-132]
```

Now the compiler puts the float value in the constant pool, and the
operation reads it directly. Where it fits a 4-byte float, the later
constant pass makes it an `FMULC` or `FDIVC`:

```
while(g<100) g=g*2+1;

before                                after
I2F rsp[-132], glob[104]
FJNLS 6, rsp[-216], rsp[-132]         FJNLS 4, rsp[-208], glob[160]
I2F rsp[-132], glob[88]
FMUL rsp[-124], rsp[-216], rsp[-132]  FMULC rsp[-124], rsp[-208], 2
I2F rsp[-116], glob[100]
FADD rsp[-216], rsp[-124], rsp[-116]  FADD rsp[-208], rsp[-124], glob[144]
JMP -6                                JMP -3
```

Assignments (`float f=3;`), arguments (`Half(9)`) and `return 1;` were
already converted when compiling, with `FLDC`. An int *variable* still needs
`I2F` (checks 21 and 22).

The change is in `ASTECodeGen` (`Process.h`, the float/int branch of a
binary operator, `IntConstValue`). On the way, an inlined body with no
frame no longer keeps its `ADDSP 0` pair: `Half(9)` above is now a single
`FDIVC` into `h`.

## Results

- VM (default, `-inline=0`, `-rvo=0`, both), `-native` and Node: all ok.
  The old compiler is also right, only slower.
- 172 programs of `claude/` and `games/`: 2,365,111 → 2,354,228
  instructions; the 5,537 `I2F`s of a constant are gone.
- Perf suite (`run.py -n 7`, medians): `out_music` 4.63 → 4.27 s, the rest
  unchanged. `micro_float` showed 0.79 → 0.83 s, but that is the memory
  layout: with identical instructions it takes 0.72–0.83 s depending only on
  where the stack sits (`#pragma STACK_SIZE` moved by 8–56 bytes), and the
  old and new builds differ by 15% on the same code.
