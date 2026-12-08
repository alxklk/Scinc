# Unused values no longer copied out (2026-12-06)

**Result:** the VM runs the suite **1.05× faster** (geometric mean of
medians over 19 programs; 1.055× over the 13 longer than 0.2 s).
`micro_int` gains 1.22×, the fixed-point programs 1.03–1.10×, and the rest
are within noise. The JS backend is unchanged, as expected. All programs
print the same as before.

This is step 1 of the peephole list in `INTERPRETER_RECOMMENDATIONS.md`
§6.1 (interpreter source). It is in commit `1415363` of the interpreter.

## The change

The compiler stored the value of every postfix `++`/`--` and compound
assignment in a temporary, even where nothing reads it. `micro_int`'s loop:

```cpp
for(int i=0;i<100000000;i++)
    s+=i^(i>>3);
```

before, 9 instructions a pass:

```
LS   rsp[-24], rsp[-28], glob[24]
JMPZ 8, rsp[-24]
SHR  rsp[-24], rsp[-28], glob[28]
XOR  rsp[-20], rsp[-28], rsp[-24]
ADD  rsp[-32], rsp[-32], rsp[-20]
MOV4 rsp[-16], rsp[-32]      ; value of "s+=..."
MOV4 rsp[-24], rsp[-28]      ; old value of "i++"
INC  rsp[-28]
JMP  -8
```

after, 7:

```
LS   rsp[-20], rsp[-24], glob[24]
JMPZ 6, rsp[-20]
SHR  rsp[-20], rsp[-24], glob[28]
XOR  rsp[-16], rsp[-24], rsp[-20]
ADD  rsp[-28], rsp[-28], rsp[-16]
INC  rsp[-24]
JMP  -6
```

How:
- `ASTNODE::valueUnused` (`Syntaxx.h`) marks an expression whose value
  nobody reads. It is set in `Process.h` for:
  - the top node of a statement: `ProcessExpressionTop` already gives the
    statement's `Expr` node a `Void` destination, used before only to skip
    copying an unused call result;
  - the step of `for` (`ForIter`);
  - the left side of a comma, and the right side when the comma's own value
    is unused.
- Postfix `++`/`--` (int, pointer, float) with an unused value compiles like
  prefix: no copy of the old value. The "lvalue required" check stays.
- Int and float compound assignments (`+=`, `-=`, `*=`, ..., `|=`) with an
  unused value don't copy the result out; the variable itself stands for
  the value.
- `-noopt` gives the old code, because `ProcessExpressionTop` sets the
  `Void` destination only with optimizations on. `ForIter` checks the same
  flag.

A separate flag, not the `Void` destination on inner nodes: the cast and
function-pointer code also read `dest`, so a `Void` there could have changed
`(void)x;`.

## Timings

Both builds from the same source, the base at `df04b0f` and the new one
with this change, with `build_opt.sh`'s flags and `USE_DISPATCH`, g++ 13.3,
i7-1355U. `./run.py -n 11`, the two builds in turn.

The machine was noisier than in earlier reports: some runs were up to 30%
faster than the rest, for both builds and on any program. The best times
moved with those runs, so this report compares **medians**. A first run of 7
gave the same medians to within 2% (in `report_unused_values.json`).

| program | base best (median), s | new best (median), s | new vs base, medians | same output |
|---|---|---|---|---|
| `micro_int` | 1.442 (1.874) | 1.305 (1.536) | 1.22× | yes |
| `micro_float` | 0.989 (0.989) | 0.972 (0.973) | 1.02× | yes |
| `micro_call` | 0.535 (0.593) | 0.562 (0.567) | 1.05× | yes |
| `micro_array` | 0.946 (0.992) | 0.954 (0.955) | 1.04× | yes |
| `out_music` | 4.772 (5.414) | 4.820 (5.378) | 1.01× | yes |
| `dragon` | 0.397 (0.400) | 0.391 (0.396) | 1.01× | yes |
| `primes` | 0.113 (0.114) | 0.113 (0.114) | 1.00× | yes |
| `primes_modulo` | 0.004 (0.005) | 0.004 (0.005) | 1.04× | yes |
| `antiprime` | 2.874 (3.118) | 2.948 (3.110) | 1.00× | yes |
| `jm_muller_fixed` | 4.801 (5.481) | 3.785 (4.997) | 1.10× | yes |
| `sqrt_2_ratapprox_fixed` | 2.816 (2.885) | 1.955 (2.699) | 1.07× | yes |
| `factorial_fixed` | 0.838 (0.842) | 0.752 (0.800) | 1.05× | yes |
| `pi_fixed` | 0.687 (0.689) | 0.641 (0.645) | 1.07× | yes |
| `fib_fixed` | 0.524 (0.528) | 0.507 (0.512) | 1.03× | yes |
| `sqrt_fixed` | 0.229 (0.230) | 0.215 (0.215) | 1.07× | yes |
| `pi_c` | 0.016 (0.017) | 0.014 (0.015) | 1.14× | yes |
| `simple_fractal` | 0.004 (0.005) | 0.004 (0.005) | 1.01× | yes |
| `sierpinski` | 0.003 (0.003) | 0.003 (0.003) | 0.99× | yes |
| `pi_naive` | 0.003 (0.003) | 0.003 (0.003) | 1.01× | yes |

Geometric mean of the medians: **1.047×** over all, **1.055×** over the 13
longer than 0.2 s.

Why the gain is small except in `micro_int`: most hot loops spend their
instructions elsewhere. `antiprime` is mostly `%` and comparisons,
`out_music` float arithmetic and calls into natives, and the fixed-point
programs struct copies and calls. Over all 351 examples, the change removes
0.5% of the compiled instructions; in a loop like `micro_int`'s it removes
2 of 9.

### JS backend

`./run.py --js -n 7`, on the programs that gained most in the VM:

| program | base best (median), s | new best (median), s | new vs base, medians |
|---|---|---|---|
| `micro_int` | 0.450 (0.469) | 0.467 (0.468) | 1.00× |
| `jm_muller_fixed` | 3.684 (4.100) | 3.804 (3.940) | 1.04× |
| `sqrt_2_ratapprox_fixed` | 1.865 (2.242) | 1.916 (2.214) | 1.01× |
| `pi_fixed` | 0.658 (0.747) | 0.718 (0.725) | 1.03× |
| `pi_c` | 0.230 (0.231) | 0.224 (0.226) | 1.02× |

No change beyond noise. With stack words as JS locals
(`report_js_steps.md`), V8 already drops a copy nobody reads.

## Checks

- **New test** `claude/tests/unused_values.cpp`: forms with the value unused
  next to forms with it used (`c=b++`, `e=(b+=5)`, `arr[i++]`, `twice(i++)`,
  `while(n--)`, `*p++=7`, struct members, `for` steps, commas). g++, the
  base build, the new build, `-noopt` and Node print the same.
- **All examples compile the same:** each of the 351 `.cpp` files in
  `examples/` compiled with both builds (`-asm`) gives the same errors or
  none.
- **Output:** the 117 programs of `js_check.py` print the same with the base
  and the new VM.
- **JS:** `js_check.py` with the base and new generators on the same 117:
  all the same, except `files_js`, which counts its runs in a file. Run in
  fresh folders, it prints the same with both.
- **Regression suite** (`examples/tests/test.py`): 77 OK; the known three
  (`macro`, `seqpoint`, `sizeof`) fail.

## Found on the way

Testing this showed bugs that were there before the change and remain after
it (`INTERPRETER_RECOMMENDATIONS.md` §2.10):
- `w+=u-=7` is grouped from the left: `w=9, u=9` where C gives `2, 2`.
- The comma operator had no value (`v=(u++, u)` gave 0), and a comma of
  three parts stopped the compiler with an internal error. **Fixed** after
  this report: `ASTECodeGenBinaryOp` gives `,` its right side's value. Test:
  `claude/tests/comma.cpp`.

## Next

The rest of §6.1: fuse compare and branch (`LS` + `JMPZ`), test at the
bottom of loops, constants in instructions. Together they would take
`micro_int`'s loop from 7 to 5 instructions. Unlike this step they need new
opcodes in the VM, `JSGen.h` and the disassembler.
