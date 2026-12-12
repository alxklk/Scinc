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
| (then 2 again) | | removes the copies around the inlined bodies | |
| 4. instruction forms | `ProcessMovs`, `ProcessConstOperands` | `MOV n` → `MOV1/4/8`; a constant operand → `ADDC`, `JLSC`, ... | always on |

`Scinc -v` prints what stages 2 and 3 did:

    Inlined 51 calls (limit 14 instructions)
    NRVO in 17 functions, 7 copies removed
    this folded in 30 inlined method bodies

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

It makes five changes:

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
4. **Constant folding after inlining:** `h=f*f+1` converts the int 1 to a
   float at run time each time (`I2F rsp[-48], glob[40]`). A float constant
   in the pool would do, and the front end could do it as well.
5. **Inlining non-leaf bodies** leaves an inner `ADDSP` pair, and stage 2
   then skips the whole caller. For example, an inlined
   `float len(float x, float y){return sqrt(x*x+y*y);}` still copies
   `sqrt`'s result twice: into `len`'s result slot inside the pair, then to
   where `len`'s value goes. Moving the copied body's offsets instead,
   as for leaves, would let stage 2 work there too.
6. **Real RVO** (the callee builds the result in the caller's variable)
   needs a hidden pointer argument, as in C++. That changes the calling
   convention for the VM, the JIT, the JS and native back ends, and the
   natives' callbacks. With inlining most small struct functions don't
   make a call any more, so this is worth it only for big ones.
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
