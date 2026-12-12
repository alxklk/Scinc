# Scinc compiler optimizations

The compiler makes bytecode in three stages. Each stage removes copies and
calls the stage before it left. The listings below come from `Scinc -asm`.
They are the `main`/function parts of `prog.cpp.asm`; the instruction set
is in [Bytecode.md](Bytecode.md).

| stage | where (`scinc-lang`) | what | switch |
|---|---|---|---|
| 1. destination passing | `Process.h`, expression code generation | an expression's result goes straight into the variable it is assigned or returned to | always on |
| 2. copy removal and NRVO | `ProcessCopyOpt`, `Process.h` | removes copies of results and temporaries in the finished code of each function; after inlining, also the `this` of inlined method bodies | `-rvo=0` turns it off |
| 3. inlining | `ProcessInline`, `Process.h` | copies small functions into the places that call them | `-inline=N`, default 14, `-inline=0` off |
| (then 2 again) | | removes the copies around the inlined bodies; simplifies the loads of scratch registers (fields through pointers and references); copies an array element to or from a variable in one instruction | |
| 4. instruction forms | `ProcessMovs`, `ProcessConstOperands` | `MOV n` → `MOV1/4/8`; a constant operand → `ADDC`, `JLSC`, ... | always on |
| 5. loop back jumps | `ProcessLoopJumps`, `Process.h` | a loop's `JMP top` to its integer exit test becomes the inverted test, jumping into the body | off with `-rvo=0` |

`Scinc -v` prints what stages 2, 3 and 5 did, here for
`claude/perf_suite/fib_fixed.cpp`:

    Inlined 19 calls (limit 14 instructions)
    NRVO in 8 functions, 79 copies removed
    this folded in 3 inlined method bodies
    scratch registers: 9 OFFS folded, 4 reloads removed, 0 loads made direct, 49 array elements in one instruction, 12 element loads/stores fused (LDX..STP)
    loop back jumps made exit tests: 33

## How a call works

This explains the listings below. More is in [Bytecode.md](Bytecode.md).

- **Memory to memory:** every operand is a memory place. `rsp[-12]` is 12
  bytes below the stack pointer.
- **The caller's frame:** the caller puts the arguments and the result slot
  at the top of its own frame, then runs `CALL`.
- **`CALL` doesn't move SP:** the callee's `ADDSP n` makes its own frame on
  top. The caller's argument and result places are then below the callee's
  frame, at `rsp[-n-...]`.
- **The callee's frame**, from SP down:
  - the call area: arguments and result slots of the calls it makes;
  - the temporaries of its expressions;
  - its locals.

## 1. Destination passing

The compiler gives an expression the place its value is going to: the
variable on the left of `=`, or the result slot for `return`. The
expression's top node then writes its result there, instead of into a
temporary that is copied afterwards:

```
x=a+b;     ADD rsp[-88], rsp[-100], rsp[-96]      (not ADD tmp,a,b + MOV4 x,tmp)
z=a<b;     LS  rsp[-80], rsp[-100], rsp[-96]
f=a*0.5;   FMULC rsp[-72], rsp[-56], 0.5
```

### Who gets a destination

A parent passes its destination on only to a child whose value is the
parent's whole value (since 2026-12-12):

| node | gets it from | writes it with |
|---|---|---|
| right side of `=` | `=` | the top node, as before |
| `return expr` | the result slot (not for reference returns) | the top node |
| both branches of `?:` | the `?:` | each branch's top node; a plain value is copied in its branch |
| `a, b` | the comma | `b` |
| a call: `v=F(x)`, `v=a.M()`, `v=p->M()`, a user operator (`v=a+b`, `v=-a`) | `=`, `?:`, `return`, ... | the copy out of the result slot goes straight to `v` |
| `-x`, `~x`, `!x` | | `NEG`, `FNEG`, `NOT`, `LNOT`, `FEQ` |
| arithmetic, comparisons, casts, `&x` | | as before |

When the node's result type doesn't match the destination, or the
destination is a reference (`arr[i]`, `*p`, `obj.field` through a pointer),
the node uses a temporary and the parent converts or stores, as before.

### Side effects, as in C++

In C++17 the right side of `=` is evaluated completely before the
assignment, and `return`'s value is complete before the function's locals
are destroyed. The destination keeps that order because a node writes it
only as its last step, after it has read everything it needs. Hence these
rules:

- **Never to one operand of a binary operator.** In
  `x = x + (c ? 1 : 2)`, a branch writing `x` would change the `x` that `+`
  reads afterwards.
- **Not to `&&` and `||`:** `x = x && F(x)` would write `x` before `F`
  reads it.
- **Not inherited by calls:** a call takes a destination only when its
  parent passes it. Before, a call copied its parent's destination just to
  learn whether its value was ignored. Now only "ignored" is copied, so
  `x = x + f(1)` doesn't write `x` from `f`'s result before the `+`.
- **A call's result goes to the destination after the call returns.**
  `g = BumpG()` (which changes `g` itself) and `x = Inc(&x)` (which changes
  `x` through a pointer) end with the returned value, as in C++.
- **`char` results are not copied straight from a call's 4-byte result
  slot** into a 1-byte variable.

### Examples

Without stages 2 and 3 (`-inline=0 -rvo=0`), so this is the front end
alone. Before:

```
y=-a;                      NEG  rsp[-56], rsp[-100]
                           MOV4 rsp[-84], rsp[-56]
w=c ? a : b;               JMPZ 3, rsp[-92]
                           MOV4 rsp[-56], rsp[-100]
                           JMP 2
                           MOV4 rsp[-56], rsp[-96]
                           MOV4 rsp[-76], rsp[-56]
x=g(a+b, c*2);             ...
                           CALL 8 ; int g
                           MOV4 rsp[-48], rsp[-4]
                           MOV4 rsp[-88], rsp[-48]
```

After:

```
y=-a;                      NEG  rsp[-84], rsp[-100]
w=c ? a : b;               JMPZ 3, rsp[-92]
                           MOV4 rsp[-76], rsp[-100]
                           JMP 2
                           MOV4 rsp[-76], rsp[-96]
x=g(a+b, c*2);             ...
                           CALL 8 ; int g
                           MOV4 rsp[-88], rsp[-4]
```

`return` with `?:`. `Pick` went from 10 instructions to 7, and its frame
from 12 bytes to 8:

```cpp
int Pick(int c, int a, int b){ return c ? a+1 : b*2; }
```

```
before                              after
ADDSP 12                            ADDSP 8
JMPZ 4, rsp[-20]                    JMPZ 3, rsp[-16]
ADDC rsp[-12], rsp[-24], 1          ADDC rsp[-12], rsp[-20], 1   result slot
MOV4 rsp[-4], rsp[-12]              JMP 2
JMP 3                               MULC rsp[-12], rsp[-24], 2   result slot
MULC rsp[-8], rsp[-28], 2           ADDSP -8
MOV4 rsp[-4], rsp[-8]               RET
MOV4 rsp[-16], rsp[-4]
ADDSP -12
RET
```

A struct `?:` returned: three 16-byte copies on each path become one.

```cpp
V Sum(int c, V a, V b){ return c ? Add(a,b) : a; }
```

```
before                              after
CALL 8 ; V Add                      CALL 8 ; V Add
MOV rsp[-80], rsp[-16], 16          MOV rsp[-80], rsp[-16], 16   slot -> result slot
MOV rsp[-64], rsp[-80], 16          JMP 2
JMP 2                               MOV rsp[-80], rsp[-100], 16  a -> result slot
MOV rsp[-64], rsp[-116], 16
MOV rsp[-96], rsp[-64], 16
```

### Arguments

An argument's slot is in the call area, the same memory that every call
made while the arguments are computed uses for its own arguments. So the
front end computes arguments into temporaries and then copies them into
their slots. Which arguments contain a call (a user operator is one too) is
known only during code generation.

Stage 2 removes those copies afterwards: `OP t,...` followed by a few
unrelated instructions and then `MOV slot,t` becomes `OP slot,...`.
`g(a+b, c*2)` is now:

```
ADD  rsp[-8], rsp[-100], rsp[-96]
MULC rsp[-12], rsp[-92], 2
CALL 8 ; int g
```

A `?:` argument is computed in each branch, and the copy comes after the
branches meet. Stage 2's "join" rewrite (below) makes each branch write the
slot. `F(c ? x : y, -x)`:

```
before                          after
JMPZ 3, c                       JMPZ 3, c
MOV4 rsp[-56], x                MOV4 rsp[-8], x
JMP 2                           JMP 2
MOV4 rsp[-56], y                MOV4 rsp[-8], y
NEG  rsp[-12], x                NEG  rsp[-12], x
MOV4 rsp[-8], rsp[-56]          CALL 8 ; int F
CALL 8 ; int F
```

What still goes through a copy:
- **a plain variable** (`F(x)`): the copy into the slot is the pass by
  value itself;
- **a call as an argument** (`F(G(x))`, `H(v, Mk(3))`): `G` puts its result
  in its own result slot at the top of the call area, and it is copied to
  `F`'s slot. `G` would have to run with its frame moved down to `F`'s
  slot: an `ADDSP` pair around the call (worth it for big structs only),
  or an offset in `CALL` (a VM, `-native` and JS change);
- **an argument with a call, before another call** (`F(G(x)+1, G(y))`):
  `G(x)+1` waits in a temporary, because `G(y)` uses the same slots.

### Results

`examples/claude/tests/dest_passing.md` has the cases, the checks and the
numbers. In short:
- `dest_passing.cpp` (44 checks) gives g++'s output in the VM (all three
  stages on, and with `-inline=0` and `-rvo=0`), with `-native`, and under
  Node.
- All other tests and programs give the same output as before.
- Over the 135 test programs, the front end alone makes 2.2% fewer
  instructions, and all stages together 1.4% fewer. No program got bigger.
- Stage 2 had already removed most of these copies after the fact (also in
  `Pick` and `Sum` above), so run-time counts barely change:
  `simple_fractal` −4.7%, `dragon` −0.3%, the rest under 0.01%. What only
  the front end removes is the copy after a `?:` whose branches are plain
  values (`w=c?a:b`): two writes reach that copy, and stage 2 left it
  until the join rewrite (it now catches this one too, and `?:`
  arguments).
  Frames get smaller too, because the temporaries aren't reserved
  (`Pick` 12 → 8 bytes, `Sum` 80 → 64).
- Big structs gain where stage 2 can't reach: it only tracks values up to
  64 bytes. `return *this-tmp` in the 1004-byte `fixed` class's operators
  now saves one 1004-byte copy per call.
- Times (medians) are unchanged within noise in the VM and Node. With
  `-native`, two `fixed` programs are 2–4% slower although their hot
  loops are byte-identical; likely code placement in libtcc's output.

Until 2026-12-07, `-noopt` turned destination passing off.

## 2. Copy removal and NRVO

Stage 2 works on the finished bytecode of one function at a time. It knows
which part of the frame each offset is in: locals, temporaries, call area,
or the caller's places. From that it finds whether a value is still needed:
it walks every path from an instruction, through the jumps, to the next
write or read of the same bytes. A call reads only the part of the call
area its callee reads, and everything whose address has been taken.

It makes six changes:

- **NRVO:** when every `return` copies the same local (or temporary) `r`
  into the result slot, right before the function returns, `r` is placed
  in the result slot itself and the copies go.
- **Backward:** `OP t,...` followed by `MOVn b,t` becomes `OP b,...`, when
  nothing reads `t` afterwards.
- **Join:** the same as Backward where paths meet. When every path into
  `MOVn b,t` ends in an instruction writing `t` (the branches of `?:`),
  those instructions write `b` and the `MOV` goes. The instructions between
  them and the `MOV` must leave `t` and `b` alone and lead nowhere else.
- **Forward:** `MOVn t,a` followed (in the same straight run) by an
  instruction that reads `t` makes that instruction read `a`, and the
  `MOV` goes, when nothing reads `t` afterwards.
- **this folding** (after inlining): an inlined method body on a local or
  global object reaches its fields through `this`; those become the
  object's own places and the `IAM`/`NOTME` pair goes. See below.
- **Scratch registers** (after inlining): a field through a pointer or a
  reference, or an array element, is loaded with fewer instructions, and
  after inlining a reference to a known variable reads that variable. See
  below.

Removed instructions are deleted. Jumps, `SWITCH` tables, call links,
function addresses and the source-line map are moved to match.

### Example: a struct returned by value

```cpp
struct V { float x,y; };
V Add(V a, V b){ V r; r.x=a.x+b.x; r.y=a.y+b.y; return r; }
...
    V q=Add(p,p);
```

Before, `-inline=0 -rvo=0`:

```
; V Add
0008 ADDSP 24
0009 FADD rsp[-24], rsp[-56], rsp[-72]     r.x = a.x+b.x   (r is a local)
0010 FADD rsp[-16], rsp[-48], rsp[-64]     r.y = a.y+b.y
0011 MOV rsp[-40], rsp[-24], 16            copy 1: r -> result slot
0012 ADDSP -24
0013 RET
; in main
0038 MOV rsp[-48], rsp[-108], 16           argument b = p
0039 MOV rsp[-32], rsp[-108], 16           argument a = p
0040 CALL 8 ; V Add
0041 MOV rsp[-64], rsp[-16], 16            copy 2: result slot -> temporary
0042 MOV rsp[-92], rsp[-64], 16            copy 3: temporary -> q
```

After, `-inline=0`:

```
; V Add
0008 ADDSP 24
0009 FADD rsp[-40], rsp[-56], rsp[-72]     r is the result slot (NRVO)
0010 FADD rsp[-32], rsp[-48], rsp[-64]
0011 ADDSP -24
0012 RET
; in main
0033 MOV rsp[-48], rsp[-108], 16
0034 MOV rsp[-32], rsp[-108], 16
0035 CALL 8 ; V Add
0036 MOV rsp[-92], rsp[-16], 16            result slot -> q: the one copy left
```

The last copy can't go without changing the calling convention. The result
slot is at a fixed place above the caller's SP, not at `q`.

Scalars work the same way:
- `int Sq(int a){ int r=a*a; return r; }` becomes one `MUL` into the
  result slot.
- `k=k+Sq(k)` reads the result straight from the slot:
  `ADD rsp[-68], rsp[-68], rsp[-4]`.

### When it holds back

- **Different values returned** (`if(c) return a; return r;`): no NRVO.
- **Something runs between the copy and the return**, such as a destructor:
  no NRVO. Scinc copies the local and then destroys it, and the destructor
  could change what would be returned. C++ would build the local in place
  and not destroy it.
- **The returned local's address may be reached from another variable** (an
  address taken below it in the frame): no NRVO.
- **Any function takes the address of its own call area:** NRVO is off for
  the whole program. A callee's result slot could then be what `this` or a
  pointer argument points to, and building the result there would overwrite
  what the callee is still reading.
- **Frames that aren't plain** (`$init$`; a body that still has a copy of a
  non-leaf function inlined, with its own `ADDSP` pair): the function is
  left alone.
- **Block copies whose ends may overlap** (both through pointers): kept.

The cases are tested in `examples/claude/tests/return_copies.cpp`.

### this folding

A method call is wrapped in `IAM obj` / `NOTME`. `IAM` saves `this` and
sets it to `&obj`; the body reaches the fields as `this[N]`; `NOTME` brings
the old `this` back. After a body is inlined, `obj` is often a local or a
global, and `this[N]` is then a known place. `float2.cpp`, `y=x*1.5`:

```
before                              after
IAM rsp[-72]
FMUL rsp[-16], this[0], rsp[-24]    FMUL rsp[-16], rsp[-72], rsp[-24]
FMUL rsp[-8], this[8], rsp[-24]     FMUL rsp[-8], rsp[-64], rsp[-24]
MOV rsp[-56], rsp[-16], 16          MOV rsp[-56], rsp[-16], 16
NOTME
```

That removes two instructions and a push and pop of `this` per call. It
also helps the rest of stage 2: `IAM rsp[-72]` takes `x`'s address, so
stage 2 treated `x` as reachable through a pointer in the whole function
and kept every copy involving it. Without the `IAM`, `x` is an ordinary
local again.

The rules, checked for each `IAM`...`NOTME`:

- **The object is on the stack or a global** (`IAM rsp[...]`,
  `IAM glob[...]`). Through a pointer (`p->M()` is `SAR0 p; IAM sa0[0]`)
  it stays: the body may load other pointers into `sa0`.
- **No `CALL` or `ICALL` inside.** A method that calls another method of
  the same object (`Foo(){ Bar(); }`) passes `this` on in the register,
  with no `IAM` of its own. Native calls are fine: built-in functions and
  native class methods (`Graph`, `CSound`, `CWinSys`, which have no fields
  and get no `IAM`) take only their arguments. (A native could read
  `ScincVM::segs[SEG_THIS]`; none does, and `ScincVM.h` now says not to.)
- **No jump into or out of the block, no `RET`.** An inlined body's
  `return` is a jump to its end, inside the block.
- **`ADDSP` inside** (a body that still has its own frame): after
  `ADDSP 32`, the object at `rsp[-196]` is at `rsp[-228]`. The shift must
  be the same at both ends of each jump and zero at `NOTME`.
- **Nested blocks:** a method on a member, `IAM this[16]`, refers to the
  outer object: it becomes `IAM rsp[-180]` and is folded in turn. Inside an
  inner block that stays, `this[]` belongs to the inner object and is left
  alone.
- **`THAT dst`** (the address of `*this`) becomes `LEA dst, rsp[-72]`.

Over the 138 test programs, 299 of 496 pairs go (−2.7% instructions). The
rest are calls that weren't inlined and calls through a pointer. Tested in
`examples/claude/tests/this_fold.cpp` (24 checks).

### Scratch registers

A field through a pointer or reference goes through a scratch register:
`SARn p` loads the address in `p` into `san`, then `san[k]` is the byte `k`
from it. Each access was compiled on its own: compute the field's address,
load it, use it. `float2.cpp`, `operator+(const float2& r)`:

```
before                              after
OFFS rsp[-12], rsp[-48], 0          SAR2 rsp[-48]
SAR2 rsp[-12]                       FADD rsp[-44], this[0], sa2[0]
FADD rsp[-44], this[0], sa2[0]      FADD rsp[-36], this[8], sa2[8]
OFFS rsp[-12], rsp[-48], 8
SAR2 rsp[-12]
FADD rsp[-36], this[8], sa2[0]
```

Three rewrites at each load `SARn S`:

1. **`OFFS t,p,k` before it:** the load reads `p` and the uses get `+k`;
   the `OFFS` goes. `t` must not be read again; `p` must not change in
   between.
2. **A register already holds the same pointer:** an earlier load of `S`,
   in straight code, with `S` not written since, no call, and that register
   not loaded again until the last use. The load goes; its uses read that
   register. `n->v=n->v+1` loaded the same pointer into `sa0` and `sa1`:
   now `SAR0 rsp[-20]; ADDC sa0[0], sa0[0], 1`.
3. **`S` was set by `LEA S,X`** (in straight code, not written since): the
   uses read `X+k` directly and the load goes; the `LEA` too, when nothing
   reads `S` afterwards. An inlined method with a reference parameter then
   reads the argument itself. `c=a+b` with the `operator+` above:

```
before                              after
LEA rsp[-20], rsp[-144]             FADD rsp[-16], rsp[-160], rsp[-144]
OFFS rsp[16], rsp[-20], 0           FADD rsp[-8], rsp[-152], rsp[-136]
SAR2 rsp[16]
FADD rsp[-16], rsp[-160], sa2[0]
OFFS rsp[16], rsp[-20], 8
SAR2 rsp[16]
FADD rsp[-8], rsp[-152], sa2[0]
```

The uses of a load are the instructions after it up to the next load of the
register, a jump, a jump target, a call or an `ADDSP`; past that point the
register must not be read before it is loaded again, on any path. A
register is never assumed to survive a call: the callee may load it (the
VM doesn't save them; the native C code passes them through).

They run only in the pass after inlining. Before it, they would shrink
small functions under the inline limit: in `reversi.cpp` 2,720 calls were
inlined instead of 1,071 and the code doubled.

Over 174 programs of `claude/` and `games/`: 2,355,245 → 2,314,020
instructions (−1.75%), `OFFS` 53,190 → 20,875, scratch loads 198,814 →
190,513; no program grew. The fixed-point programs of the perf suite were
4–5% faster. Test: `examples/claude/tests/scratch_regs.cpp` (22 checks).

#### Array elements

`a[i]` was three instructions before the element could be used: the array's
address (`LEA t, a`, or `MOV4 t, p` for an array through a pointer), plus
`i*size` (`IDX t, i, 4`), into a register (`SARn t`). Six instructions do
it in one, `IDX` with a scratch register as its destination:

| | |
|---|---|
| `SARXn X, i, k` | `san = &X + [i]*k`: local or global arrays, `this->d[i]`, `r.d[i]`, string literals |
| `SARPn p, i, k` | `san = [p] + [i]*k`: an array through a pointer |

Rewrite 0, before the three above: at `SARn t`, when `t` was last written
by `LEA t,X` (`MOV4 t,p`) and `IDX t,i,k` and isn't read again, the load
becomes `SARXn X,i,k` (`SARPn p,i,k`) and the two go. `X`, `p` and `i`
must hold the same at the load as at the `LEA` and `IDX` (on a register or
`this`: right before it). When they may not (the register `X` is on is
loaded again in between), the new instruction goes where the `IDX` was,
if register `n` is neither read nor loaded from there to the load; the
load goes instead. `fixed.h:280`, `digits[i]*right.digits[j]`:

```
before                               after
SAR1 rsp[-1316]                      SAR1 rsp[-1316]
LEA rsp[-16], sa1[4]                 SARX2 sa1[4], rsp[-40], 4
IDX rsp[-16], rsp[-40], 4            SARX1 this[4], rsp[-48], 4
SARX1 this[4], rsp[-48], 4           MUL rsp[-32], sa1[0], sa2[0]
SAR2 rsp[-16]
MUL rsp[-32], sa1[0], sa2[0]
```
 Rewrite 2 then removes a second load of the same
element (same base, index and size, neither changed in between); rewrite 3
turns `SARPn p,i,k` into `SARXn X,i,k` when `p` was set by `LEA p,X`.

`fixed.h`, `ret.digits[index]+=rd; carry=ret.digits[index]/10;
ret.digits[index]=ret.digits[index]%10;`:

```
before                               after
LEA rsp[-28], rsp[-1308]             SARX0 rsp[-1308], rsp[-36], 4
IDX rsp[-28], rsp[-36], 4            ADD sa0[0], sa0[0], rsp[-32]
SAR0 rsp[-28]                        DIVC rsp[-44], sa0[0], 10
ADD sa0[0], sa0[0], rsp[-32]         MODC sa0[0], sa0[0], 10
LEA rsp[-28], rsp[-1308]
IDX rsp[-28], rsp[-36], 4
SAR1 rsp[-28]
DIVC rsp[-44], sa1[0], 10
LEA rsp[-28], rsp[-1308]
IDX rsp[-28], rsp[-36], 4
LEA rsp[-20], rsp[-1308]
IDX rsp[-20], rsp[-36], 4
SAR0 rsp[-28]
SAR1 rsp[-20]
MODC sa0[0], sa1[0], 10
```

`for(i...) s+=a[i];` with `int* a`: `SARP2 rsp[-24], rsp[-12], 4;
ADD rsp[-20], rsp[-20], sa2[0]`, 4 instructions a turn instead of 6.

#### Functions without a plain frame

A function with an inlined body that keeps its own `ADDSP` (an early
`return` inside it, say) has no plain frame, and the other rewrites skip
it; the CPU step of every emulator is one. Rewrites 0–3 still run there,
with stricter rules:

- any write through a pointer may change `S`, `p` or `i`;
- the temporary `t` of rewrites 0 and 1 goes only when no pointer can reach
  it: above SP or in an inlined body's frame when no address is taken
  there; in the function's own temporaries when none of them has its
  address taken. Where an offset is in the function's frame is found along
  the paths (an inlined body's early return has its own `ADDSP -n` before
  the jump); where two paths disagree, nothing is assumed;
- the walk that checks `t` is not read again follows `ADDSP`, moving its
  offset; a call ends it only while `t` is above SP;
- the `LEA` of rewrite 3 stays.

#### Results

Over the same 174 programs: 2,314,020 → 2,044,041 instructions (−11.7%),
`IDX` 137,542 → 15,529, `LEA` 137,021 → 32,883, `OFFS` 20,875 → 1,386; no
program grew. Executed instructions (profiling build, same runs):

| program | before | after | |
|---|---|---|---|
| `micro_array` | 450.5M | 286.7M | −36.4% |
| `jm_muller_fixed` | 1983.6M | 1214.9M | −38.8% |
| `sqrt_2_ratapprox_fixed` | 1075.5M | 658.1M | −38.8% |
| `pi_fixed` | 253.2M | 157.9M | −37.6% |
| `factorial_fixed` | 258.8M | 168.9M | −34.7% |
| `fib_fixed` | 192.3M | 139.5M | −27.5% |
| `dragon` | 69.3M | 56.5M | −18.5% |
| `out_music` | 1273.8M | 1153.7M | −9.4% |
| ZX Spectrum, 1200 frames | 909.5M | 677.5M | −25.5% |
| C64, 1500 frames | 890.8M | 677.8M | −23.9% |
| PC/XT, boot | 244.8M | 207.2M | −15.4% |

Time (perf suite, VM, median of 7, against the compiler before this):
`micro_array` 0.830 → 0.576 s (1.44x), `jm_muller_fixed` 3.97 → 2.71 s
(1.47x), `sqrt_2_ratapprox_fixed` 2.17 → 1.47 s (1.48x), `pi_fixed` 1.44x,
`sqrt_fixed` 1.43x, `factorial_fixed` 1.32x, `fib_fixed` 1.27x, `pi_c`
1.17x, `dragon` 1.06x, `out_music` 1.05x; the programs without arrays
unchanged. `examples/claude/perf_suite/report_array_vm.json`.

Test: `examples/claude/tests/array_elems.cpp` (27 checks).

Two-dimensional arrays need nothing more: the row goes into one register
and the element is taken from it, `m[r][q]` is `SARX1 glob[708], r, 16;
SARX2 sa1[0], q, 4`.

Left: a loop-invariant base (`SARPn p,i,k` where `p` was set before the
loop by `LEA p,X`) stays a pointer load: turning it into `SARXn X,...`
needs to know nothing in the loop writes `p`. `&a[i]` keeps `LEA` and
`IDX`: its value is stored, not used through a register, and one
instruction would need four operands (`&a[i]` is 0.46% of executed
instructions in `dragon`, about 0 elsewhere).

A fourth scratch register: not worth it. In straight code a load repeating
a still-valid earlier one whose register was reused is at most 0.7% of
executed instructions (`dragon`), 0 in the fixed-point programs and the
emulators. The rest is loads repeated every turn of a loop: `SAR1
rsp[-1316]` (`&right` in `fixed.h:280`, 4% of the fixed-point programs) and
`SARPn` with a loop-invariant pointer (11% of `dragon`). Keeping those
needs loop-invariant analysis, and then the three registers do: in the
loop at `fixed.h:280`, `&right` and `&digits[i]` (both the same every
turn) would keep two registers, and the two element loads that change
every turn would share the third.

Loop-invariant loads: postponed (TODOFIX #94). They are 7.5–8.4% of
executed instructions in four fixed-point programs, 4–5% in two more, 2.8%
on the PC/XT, 0 elsewhere; doing it needs stage 2 to insert instructions
before a loop, which it can't yet.

#### Element copies

When an element only goes to or from a variable (`x=a[i]`, `a[i]=x`),
the load of its address and the copy become one instruction. The width
is in the opcode (1, 4 or 8 bytes: `char`, `int`, `double`) and is also
the element size; a field offset is added to the base:

| before | after | C++ |
|---|---|---|
| `SARXn a,i,4` `MOV4 x, san[0]` | `LDX4 x, a, i` | `x=a[i]` |
| `SARXn a,i,4` `MOV4 san[0], x` | `STX4 a, i, x` | `a[i]=x` |
| `SARXn a,i,4` `MOV4 x, san[8]` | `LDX4 x, a+8, i` | an offset left on the use goes into the base |
| `SARPn p,i,8` `MOV8 x, san[0]` | `LDP8 x, p, i` | `x=p[i]` |

It runs last in stage 2, once the other rewrites have settled. The
address register isn't loaded any more, so the copy must be the load's
only use: nothing may read the register before it is loaded again, on any
path (the same check the reload removal uses). Not fused: an element
read and written in one statement (`a[i]+=x`, the register is used
twice), arithmetic on the element (`s+=a[i]`), an element size different
from the width (a struct element's field), and a field through a pointer
(`p[i].f`: the offset has nowhere to go).

The hot loop of `fixed::operator+` (`fixed.h:195`, after the loop-jump
change):

```
before                                   after
0244 JGEC 16, rsp[-20836], 2600          0242 JGEC 13, rsp[-20836], 2600
0245 SARX1 this[4], rsp[-20836], 4       0243 LDX4 rsp[-20832], this[4], rsp[-20836]
0246 MOV4 rsp[-20832], sa1[0]
0247 SAR1 rsp[-52060]                    0244 SAR1 rsp[-52060]
0248 SARX1 sa1[4], rsp[-20836], 4        0245 LDX4 rsp[-20828], sa1[4], rsp[-20836]
0249 MOV4 rsp[-20828], sa1[0]
0250 ADD rsp[-20820], rsp[-20832], ...   0246 ADD rsp[-20820], rsp[-20832], ...
...                                      ...
0256 SARX0 rsp[-31244], rsp[-20836], 4   0252 STX4 rsp[-31244], rsp[-20836], rsp[-20824]
0257 MOV4 sa0[0], rsp[-20824]
0258 INC rsp[-20836]                     0253 INC rsp[-20836]
0259 JLSC -14, rsp[-20836], 2600         0254 JLSC -11, rsp[-20836], 2600
```

`a=digits[i]`, `b=right.digits[i]` and `ret.digits[i]=res` take one
instruction each: a turn of the loop is 12 instructions instead of 15.

Results, against the compiler with the loop-jump change. Executed
instructions are from the profiling build, host instructions from
cachegrind (both are the same on every run); times are medians on a quiet
machine, the emulators' own time per emulated frame in turbo mode (`-f
-b`, 44 windows of 250 frames each):

| program | executed instructions | host instructions | time |
|---|---|---|---|
| `fib_fixed` | 123.9M → 107.9M (−12.9%) | −6.9% | 0.321 s → 0.292 s, 1.10x |
| ZX Spectrum | 660.1M → 619.7M (−6.1%) | | 1.131 → 1.101 ms a frame, 1.03x |
| C64 | 651.3M → 614.3M (−5.7%) | | 1.310 → 1.190 ms a frame, 1.10x |
| `dragon` | 55.3M → 54.0M (−2.4%) | −0.6% | 1.01x |
| PC/XT (boot) | 205.6M → 203.5M (−1.0%) | | |
| `pi_fixed` | 154.8M → 153.1M (−1.0%) | | 1.00x |
| `out_music` | 1148.6M → 1138.6M (−0.9%) | −0.5% | 1.01x |
| `factorial_fixed` | 155.9M → 154.7M (−0.8%) | | |
| `micro_array`, `jm_muller_fixed`, `sqrt_fixed` | 0 to −0.1% | | |

Unlike the loop-jump change, this one shows in time: the two removed
instructions per element cost a full dispatch with operand decoding,
where a `JMP` costs almost nothing. The emulators gain because their
memory and register reads are exactly these copies. (Host instructions
for the emulators aren't in the table: in turbo mode they draw pictures
by wall-clock time, so the count depends on the speed.)

Test: `claude/tests/element_moves.cpp`.

### Loop back jumps

A loop compiles to its exit test at the top and a `JMP` back to it at the
bottom. When that test is an integer comparison whose exit is the
instruction right after the `JMP`, the `JMP` becomes the inverted test,
jumping to the instruction after the top one. `Sum` in a demo:

```
before                                  after
0011 JGE 5, rsp[-12], rsp[-28]          0011 JGE 5, rsp[-12], rsp[-28]
0012 SARP2 rsp[-24], rsp[-12], 4        0012 SARP2 rsp[-24], rsp[-12], 4
0013 ADD rsp[-20], rsp[-20], sa2[0]     0013 ADD rsp[-20], rsp[-20], sa2[0]
0014 INC rsp[-12]                       0014 INC rsp[-12]
0015 JMP -4                             0015 JLS -3, rsp[-12], rsp[-28]
```

The top test still runs once, on entry; every further turn runs one
instruction fewer. It works on every integer form (`JLS`…`JNE`, the
constant forms `JLSC`…, `JMPZ`/`JMPNZ`) and needs nothing to be checked:
the test only reads, and any way of reaching the `JMP` (`continue`, the
end of the body) behaves the same. Float tests (`FJN…`) have no exact
inverse because of NaN, and keep the `JMP`. Loops whose exit test needs
an instruction first (`ADDC t, n, 1; JGE …`) also keep it: copying that
instruction would need stage 2 to insert code (TODOFIX #94).

#### Example: `fixed::operator+`

The hot loop of `claude/perf_suite/fib_fixed.cpp` adds two 2600-digit
numbers (`fixed.h:195`):

```cpp
for(int i=0;i<FIXED_DIGITS;i++)
{
	int a=digits[i];
	int b=right.digits[i];
	int res=a+b+carry;
	...
	ret.digits[i]=res;
}
```

```
before                                   after
0244 JGEC 16, rsp[-20836], 2600          0244 JGEC 16, rsp[-20836], 2600
0245 SARX1 this[4], rsp[-20836], 4       0245 SARX1 this[4], rsp[-20836], 4
...                                      ...
0257 MOV4 sa0[0], rsp[-20824]            0257 MOV4 sa0[0], rsp[-20824]
0258 INC rsp[-20836]                     0258 INC rsp[-20836]
0259 JMP -15                             0259 JLSC -14, rsp[-20836], 2600
```

A turn of the loop was 16 instructions (the `JMP`, then the test at
0244); now it is 15. The loop that clears `ret.digits` just before it
goes from 5 to 4 (`JMP -4` → `JLSC -3, rsp[-20844], 2600`). Nothing
else in the function changes.

#### Results

Executed instructions (profiling build) and run time (median of 7 runs,
the compiler before this step vs after it):

| program | instructions before | after | change | time before | after | speed-up |
|---|---|---|---|---|---|---|
| `micro_int` | 600.0M | 500.0M | −16.7% | 1.268 s | 1.117 s | 1.13x |
| `micro_array` | 286.7M | 245.8M | −14.3% | 0.617 s | 0.518 s | 1.19x |
| `fib_fixed` | 139.5M | 123.9M | −11.2% | 0.366 s | 0.366 s | 1.00x |
| `factorial_fixed` | 168.9M | 155.9M | −7.7% | 0.516 s | 0.515 s | 1.00x |
| C64 (a BASIC program) | 677.8M | 651.3M | −3.9% | | | |
| ZX Spectrum (`PRINT 2+2`) | 677.5M | 660.1M | −2.6% | | | |
| `pi_fixed` | 157.9M | 154.8M | −2.0% | 0.366 s | 0.365 s | 1.00x |
| `dragon` | 56.5M | 55.3M | −2.1% | 0.315 s | 0.315 s | 1.00x |
| PC/XT (boot) | 207.2M | 205.6M | −0.8% | | | |

Run time follows only in the tight loops. An unconditional `JMP` is the
cheapest instruction in the VM: no operands to read, and the jump is
always predicted. In a 3–4 instruction loop (`micro_*`) it is a large
share of the time; in `fib_fixed`'s 16-instruction loop, with two array
loads and a conditional, the time saved is within the measurement noise.
(Compilation is under 15 ms for all of these, so the times are the
programs.) The emulators run in real time, so their gain is spare CPU,
not speed.

Test: `claude/tests/loop_jumps.cpp`.

## 3. Inlining

A `CALL` to a function whose body is at most `-inline=N` instructions (its
final `RET` not counted) becomes a copy of the body. Methods, constructors,
destructors and operators are included.

- **Why a copy works in place:** `CALL` doesn't move SP, so the copied body
  runs in the same frame as it would after the call.
- **Returns:** a `RET` in the middle becomes a `JMP` to the end of the copy.
- **Leaves:** a function with no calls inside also loses its `ADDSP` pair,
  and its stack offsets are moved up by its frame size. It then works in
  the free space above the caller's SP, at `rsp[0]` and up.
- **Rounds:** the pass repeats, up to 4 times, so a copied body brings its
  own inlined calls along. A function is never copied into itself, and
  `main` is never copied.
- **The originals stay,** for function pointers and the calls not inlined.

Stage 2 runs before inlining, so bodies are smaller when they are measured
and copied. It runs again after inlining for the copies around each
inlined body: the arguments going in and the result coming out.

### Example: a small function in a loop

```cpp
int f(int a, int b){ return a+b; }
...
    for(int i=0;i<20000000;i++)
        s=f(s,i)&65535;
```

Neither, `-inline=0 -rvo=0`: 7 instructions in the loop, plus 5 in `f`, so
13 run per iteration.

```
; int f
0008 ADDSP 4
0009 ADD rsp[-4], rsp[-12], rsp[-16]
0010 MOV4 rsp[-8], rsp[-4]
0011 ADDSP -4
0012 RET
; the loop in main
0016 JGEC 8, rsp[-24], 20000000
0017 MOV4 rsp[-12], rsp[-24]       argument b = i
0018 MOV4 rsp[-8], rsp[-28]        argument a = s
0019 CALL 8 ; int f
0020 MOV4 rsp[-20], rsp[-4]        result -> temporary
0021 ANDC rsp[-28], rsp[-20], 65535
0022 INC rsp[-24]
0023 JMP -7
```

Inlining only, `-rvo=0`: 9 per iteration. The call is gone, but the
argument and result copies stay.

```
0016 JGEC 9, rsp[-24], 20000000
0017 MOV4 rsp[-12], rsp[-24]
0018 MOV4 rsp[-8], rsp[-28]
0019 ADD rsp[0], rsp[-8], rsp[-12]   f's body, moved above SP
0020 MOV4 rsp[-4], rsp[0]            f's own copy into its result slot
0021 MOV4 rsp[-20], rsp[-4]
0022 ANDC rsp[-28], rsp[-20], 65535
0023 INC rsp[-24]
0024 JMP -8
```

Both, the default: 5 per iteration.

```
0015 JGEC 5, rsp[-24], 20000000
0016 ADD rsp[-4], rsp[-28], rsp[-24]   s+i, read straight from s and i
0017 ANDC rsp[-28], rsp[-4], 65535
0018 INC rsp[-24]
0019 JMP -4
```

`f`'s result still goes through `rsp[-4]`, the result slot in `main`'s
call area. `printf` is called after the loop, and stage 2 counts a native
call as reading the whole call area, so the slot can't be dropped. Natives
with a fixed argument list could say which bytes they read (see below).

### Example: everything inlined

The `V` program with `Mk`, `Add`, `Len2` and `Sq`, the default:

```
0029 FLDC rsp[-32],  2.0000            Mk(1,2): y straight into the slot
0030 FLDC rsp[-16],  1.0000            x: straight into the slot
0031 MOV8 rsp[-8], rsp[-32]
0032 MOV rsp[-108], rsp[-16], 16       p = Mk(1,2)
0033 MOV rsp[-48], rsp[-108], 16
0034 MOV rsp[-32], rsp[-108], 16
0035 FADD rsp[-16], rsp[-32], rsp[-48] q = Add(p,p): Add's body, into the slot
0036 FADD rsp[-8], rsp[-24], rsp[-40]
0037 MOV rsp[-48], rsp[-108], 16
0038 MOV rsp[-32], rsp[-16], 16        q is written over next: read from the slot
0039 FADD rsp[-16], rsp[-32], rsp[-48] q = Add(q,p)
0040 FADD rsp[-8], rsp[-24], rsp[-40]
0041 MOV rsp[-92], rsp[-16], 16
...
0047 MUL rsp[-68], rsp[-8], rsp[-8]    k = Sq(5)
0048 MUL rsp[-4], rsp[-68], rsp[-68]   Sq(k)
0049 ADD rsp[-36], rsp[-68], rsp[-4]   k+Sq(k), straight into printf's argument
```

Line 38: after `q=Add(p,p)`, `q`'s only reader is the next call's argument,
and `q` is assigned again before it is read. So the value goes from the
result slot straight to the argument, and `q` isn't stored at all.

## Speed

`examples/claude/perf_suite`: `report_inline.md` (inlining) and
`report_copies.md` (copy removal and NRVO). Median times, both together,
against the compiler before either:

| program | VM | `-native` | JS (Node) |
|---|---|---|---|
| `micro_call` | 2.5× | 12.8× | 2.6× |
| `out_music` | 1.13× | 1.33× | 1.00× |
| `dragon` | 1.10× | 1.14× | 1.00× |
| 16 others | ±1% | 0.97–1.03× | same |

The gain is where small functions are called in hot code. libtcc
(`-native`) inlines nothing itself, so it gains most. V8 already inlines,
so JS gains little.

Executed VM instructions (`SCINC_PROF` build), with inlining on:

| program | `-rvo=0` | default | |
|---|---|---|---|
| `micro_call` | 180,000,015 | 100,000,015 | −44% |
| `out_music` | 1,545,876,858 | 1,283,775,899 | −17% |
| `dragon` | 83,974,549 | 77,159,191 | −8% |
| `factorial_fixed` | 268,162,071 | 266,946,352 | −0.5% |

## Taking it further

Destination passing (stage 1) and stage 2 overlap. Stage 1 is cheap and
exact, but it sees one expression and one level. Stage 2 sees whole
functions after inlining, but only bytes and instructions; it has to prove
from the code what stage 1 knows from the types. Each can go further.

### In the front end (stage 1)

Done on 2026-12-12 (see stage 1 above):
- `return expr`;
- both branches of `?:`;
- `-x`, `~x`, `!x`;
- `,`;
- call results, including methods and user operators.

Arguments were done in stage 2 instead.

Left:

1. **Implicit conversions:** in `float f = i+1;` the `+` writes an int
   temporary, then `I2F` writes `f`. The conversion is already the last
   step, so this costs nothing extra. But char widening before an
   operator (`c+1` on a `char c`) still uses a temporary of its own.
2. **Compound assignments on `char`** (`c += k`) work on an int copy and
   store it back.
3. **Temporaries reused within an expression:** each temporary now gets a
   new place until the statement ends. Freeing a temporary after its last
   use would make frames smaller and keep the hot part of the stack in fewer
   cache lines.
4. **`&&` and `||`** could write the destination when the right operand
   doesn't read it. That needs to know what the operand reads: through
   calls, pointers and references, so in practice only for plain locals
   whose address is never taken.
5. **Aliasing to keep in mind** when extending this: code that writes a
   destination piece by piece while still reading it. Struct initialiser
   lists do that, but Scinc accepts them only in declarations and in
   `return {...}`, where the destination isn't read yet. `v={v.y, v.x}` as
   an assignment is a compile error ("operator '{' is not unary prefix").

### In the bytecode (stage 2)

1. **What natives read:** a native with a fixed argument list reads only its
   arguments. With that, a value in the call area could be dropped before
   `printf` and the like (the `micro_call` slot above).
2. **Smaller frames:** after NRVO and inlining, some locals and temporaries
   are never used (`f` above still does `ADDSP 4` for nothing). Leaf bodies
   with an empty frame would drop their `ADDSP` pair. Unused locals could
   be packed.
3. **Copy propagation across joins:** done on 2026-12-12 (Join above).
4. **Int literals next to a float:** done on 2026-12-12. `h=f*f+1`
   converted the int 1 to a float at run time each time
   (`I2F rsp[-48], glob[40]`); now the compiler puts the float in the
   constant pool, and `f*10` or `x/2` become `FMULC`/`FDIVC`. The 5,537
   such `I2F`s in `claude/` and `games/` are gone (test
   `claude/tests/int_const_float.cpp`). Folding whole constant expressions
   after inlining (an inlined `Scale(2)` computing `3*2-1`) is still open.
5. **Inlining non-leaf bodies** leaves an inner `ADDSP` pair, and stage 2
   then skips the whole caller. For example, an inlined
   `float len(float x, float y){return sqrt(x*x+y*y);}` still copies
   `sqrt`'s result twice: into `len`'s result slot inside the pair, then to
   where `len`'s value goes. Moving the copied body's offsets instead,
   as for leaves, would let stage 2 work there too.
6. **Real RVO: not planned** (decided 2026-12-12). The callee would build
   the result in the caller's variable through a hidden pointer argument,
   as in C++. It would save one copy (result slot -> variable) per call
   that isn't inlined and returns a struct. The cost:
   - every access to the result in the callee goes through the pointer
     (`SAR0`, then `sa0[N]`);
   - `p=F(p)` needs an alias rule (C++ uses RVO only to initialise);
   - the calling convention changes for the VM, `ICALL`, the JS and native
     back ends, and natives calling back into Scinc.

   Small struct functions are inlined, and an inlined body writes straight
   into the destination. That leaves big functions, where the call costs
   far more than the one copy. For a hot one, raise `-inline=N` or pass the
   result by reference.
7. **`this` folding:** done on 2026-12-12 (this folding above), for
   objects on the stack or in globals. 197 of the 496 pairs still stay.
   Two more cases could go:
   - **Calls to plain functions inside the block.** A free function
     never reads `this`; a method it calls sets its own with `IAM`. So
     only a `CALL` to a method of the same object (which takes `this` in
     the register) has to stop the folding, not every `CALL`. The link
     says which function a `CALL` goes to; an `ICALL` would still stop it.
   - **Objects through a pointer** (`SAR0 p; IAM sa0[0]`). If nothing in
     the block writes `sa0` (no `SAR0`, no nested `IAM` through a
     pointer), `this[N]` could become `sa0[N]`. The block keeps the
     `SAR0` but loses the `IAM`/`NOTME` pair. Arrays of objects and
     `p->M()` in loops would gain most.

   Calls that aren't inlined keep their pair either way: the body is
   compiled once for every caller.
