# dest_passing

Destination passing, made deeper on 2026-12-12. The compiler gives an
expression the place its value is going to, and the expression's last
step writes there instead of into a temporary that is copied. Until then
only the right side of `=` got one, and only arithmetic, comparisons and
casts used it. Now these get it too:
- `return expr` (the result slot);
- both branches of `?:`;
- the last part of `a, b`;
- unary `-`, `~` and `!`;
- calls, methods and user operators.

How it works and what is left: [OPTIMIZATIONS.md](../../../OPTIMIZATIONS.md),
stage 1.

The test checks the cases where writing the destination too early would
give a different result from C++. The VM (with all optimizations, with
`-inline=0`, with `-inline=0 -rvo=0`), `-native`, Node and g++ print
`1: ... ok` to `44: ... ok`, then `all ok`.

Run it:

    cd examples/claude/tests
    Scinc dest_passing.cpp
    Scinc -inline=0 -rvo=0 dest_passing.cpp
    Scinc -js dest_passing.cpp && node dest_passing.cpp.js
    g++ -o dest_passing dest_passing.cpp && ./dest_passing

## What the lines check

- **1–2**: `x = c ? x+1 : x-1`, a branch reading `x`; `x = z ? y : x`, a
  branch that is `x` itself (no `MOV x,x`).
- **3–5**: `x=-x`, `x=~x`, `x=!x`: the operand is the destination.
- **6**: `x = x + (c ? 1 : 2)`: the `?:` is an operand of `+`, so it must
  not write `x` (it would change the `x` that `+` reads). It gets no
  destination.
- **7–8**: commas: `x = (y=3, x+y)`, `x = (x=x+1, x*2)`.
- **9**: `g = c ? BumpG() : 0`, where `BumpG` changes the global `g`: `g`
  ends with the returned value, as in C++17 (the right side is complete
  before the assignment).
- **10**: `x = c ? Inc(&x) : 0`: `x` changed through a pointer inside the
  call, then assigned.
- **11**: `x = x && Twice(x)`: `&&` gets no destination, because its right
  operand may read it.
- **12–13**: nested `?:`.
- **14–17**: conversions: an int `?:` into a `char` (`300` gives 44), a
  double `?:` into an int, ints into a float. The branch types don't match
  the destination, so the result goes through a temporary and is
  converted, as before.
- **18–19**: `arr[i] = c ? arr[i]+5 : 0`, `*p = ...`: a reference
  destination is stored through, not passed.
- **20–22**: structs: `v = c ? Add(v,w) : v`, `v = Swapped(v)` and a
  comma that changes an argument before the call.
- **23–26**: a member operator on the destination (`p = p + q`), a unary
  user operator (`p = -p`), a method on the destination (`p = p.Shift(1)`)
  and user operators in both branches.
- **27–33**: `return` with `?:`, a conversion (`int` returned as
  `float`), a struct `?:`, an `int` into a `char` result, a comma, `~` and
  float `-`.
- **34**: a `?:` assignment in a loop.
- **35–44**: `?:` as an argument, which the bytecode pass writes straight
  into the argument slot (the join rewrite, added later the same day):
  with another argument after it, on either side, in both arguments,
  nested, with a call in a branch, with a call in the next argument,
  converted to float, as a struct, in an argument of an argument, and in a
  loop that reads the destination.

## Examples

`-inline=0 -rvo=0`, so this is the front end alone. Before → after:

```
y=-a;           NEG rsp[-56],rsp[-100]; MOV4 rsp[-84],rsp[-56]  →  NEG rsp[-84],rsp[-100]
w=c ? a : b;    MOV4 tmp,a | MOV4 tmp,b; MOV4 w,tmp             →  MOV4 w,a | MOV4 w,b
x=g(...);       MOV4 tmp,rsp[-4]; MOV4 x,tmp                    →  MOV4 x,rsp[-4]
```

```cpp
int Pick(int c, int a, int b){ return c ? a+1 : b*2; }
```

```
before                              after
ADDSP 12                            ADDSP 8
JMPZ 4, rsp[-20]                    JMPZ 3, rsp[-16]
ADDC rsp[-12], rsp[-24], 1          ADDC rsp[-12], rsp[-20], 1
MOV4 rsp[-4], rsp[-12]              JMP 2
JMP 3                               MULC rsp[-12], rsp[-24], 2
MULC rsp[-8], rsp[-28], 2           ADDSP -8
MOV4 rsp[-4], rsp[-8]               RET
MOV4 rsp[-16], rsp[-4]
ADDSP -12
RET
```

Arguments are left to stage 2 (copy removal). It now finds
`OP tmp,...; <unrelated>; MOV slot,tmp` as well as the case where the two
are next to each other. `x=g(a+b, c*2)` with all stages:

```
before                              after
ADD  rsp[-56], rsp[-100], rsp[-96]  ADD  rsp[-8], rsp[-100], rsp[-96]
MULC rsp[-12], rsp[-92], 2          MULC rsp[-12], rsp[-92], 2
MOV4 rsp[-8], rsp[-56]              CALL 8 ; int g
CALL 8 ; int g
```

A `?:` argument: each branch writes a temporary and the copy into the slot
comes after the branches meet, so the bytecode pass's straight-line
rewrite can't remove it. The join rewrite walks back from the copy over
every path; when each one ends in a write of the temporary, those writes go
to the slot instead. `F(c ? x : y, -x)`:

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

## Test results

The new compiler against the one before this change (inlining and copy
removal in both), comparing stdout and exit code:

- **`examples/tests` and `examples/claude/tests`:** 137 programs, in the
  VM, with `-native` and with `-js` under Node. 135 are the same in each
  mode; `switch_bench` prints timings and `files_js` lists files.
- **This test and `return_copies.cpp`:** the same output as g++ in every
  mode and option.
- **Emulators:** ZX Spectrum and C64 give identical screenshots and sound
  (18 and 23 MB of samples). The PC/XT, AT 286 and AT 386 boots give
  identical screens and CPU registers.
- **t2fc and tvdemo:** 26 tmux screens are identical. The 10 graphic
  builds give pixel-identical screenshots. The `-js` pages print the same.

Compiled size, summed over the 137 test programs (the 15 that are meant
not to compile excluded):

| | before | after | |
|---|---|---|---|
| front end alone (`-inline=0 -rvo=0`) | 18,338 | 17,928 | −2.2% |
| all stages | 20,897 | 20,614 | −1.4% |

No program got bigger. The most saved: this test (−57 instructions),
`tests/bigint.cpp` (−33), `cond_call.cpp` (−29).

Run time. Stage 2 had already removed most of these copies after the fact,
so the difference is small. Executed VM instructions (`perf_suite`,
`SCINC_PROF` build): `simple_fractal` −4.7%, `dragon` −0.3%, the other 17
programs under 0.01%. Times, median of 7 runs:

| program | VM | `-native` | JS |
|---|---|---|---|
| `out_music` | 4.648 → 4.633 | 3.723 → 3.730 | 0.149 → 0.149 |
| `dragon` | 0.327 → 0.329 | 0.235 → 0.234 | 1.086 → 1.114 |
| `sqrt_2_ratapprox_fixed` | 2.247 → 2.255 | 0.837 → 0.869 (15 runs) | 2.025 → 2.023 |
| `jm_muller_fixed` | 4.150 → 4.145 | 1.585 → 1.611 (15 runs) | 3.535 → 3.533 |
| the other 15 | ±1% | ±1% | ±1% |

These are the same within noise, except two `fixed` programs with
`-native`: 3.7% and 1.6% slower, repeatably over 15 runs. Their code has
fewer copies now: `return *this-tmp` in `fixed`'s operators puts the
1004-byte value straight into the result slot, saving one 1004-byte copy
per call (stage 2 doesn't touch copies over 64 bytes). Their hot loops are
byte-identical before and after. The likely cause is where libtcc places
the code, not more work; it hasn't been tracked further.

Raw times: `perf_suite/report_dest_vm.json`, `report_dest_native.json`,
`report_dest_js.json`.

### The join rewrite

Measured against the compiler with everything above:

- **Output:** checks 35–44 (and all others) match g++ in the VM (all
  stages, `-inline=0`, `-inline=0 -rvo=0`), with `-native` and under Node.
- **Everything else:** as for the change above, all the same: the test
  programs in all three modes (the usual 2 of 137 differ), the emulators,
  the t2fc/tvdemo tmux screens and graphic builds. Two tvdemo screenshots
  first differed by the text cursor: it blinks with a 530 ms phase from
  start-up, and the 5 s screenshot fell on either side of a phase change.
  Taken at six delays, both compilers' builds blink the same.
- **Size with `-inline=0`:** 17,387 → 17,341 instructions over the test
  programs; 10 programs smaller, none bigger. The most: this test (−16),
  `cond_ref.cpp` (−9), `assign_chain.cpp` (−7), `cond_call.cpp` (−5).
- **Size with inlining:** 20,817 → 21,615. Functions such as
  `return c ? a : b` drop under the 14-instruction inlining limit and are
  inlined: in `return_copies.cpp` 51 calls were inlined before, 72 now.
  Without those two tests: 19,391 → 19,361.
- **Run time:** of the 19 `perf_suite` programs only `sierpinski` gets
  different bytecode (53 → 52 instructions), so no timing run.
