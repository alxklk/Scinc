# Loops tested at the end (2026-12-06, rolled back)

**Rolled back:** this change is not in the interpreter. It made the
compiler bigger and harder to maintain for a small gain. The report stays as
the measurement, for deciding later. Its test, `loop_end_test.cpp`, was
removed with it.

**Result:** step 3 of the peephole list (`INTERPRETER_RECOMMENDATIONS.md`
§6.1 in the interpreter's source) makes the VM **1.02× faster** than step 2
over the 19 suite programs (1.025× over the 13 longer than 0.2 s). The JS
backend is unchanged overall (0.997×); `micro_int` under Node is 5% slower.
The compiled code is 1.7% longer, since each loop carries a second copy of
its condition. All programs print the same.

With steps 1–3 together the VM is **1.17× faster** than before the peephole
work (**1.20×** over the long programs), the JS backend 1.07× (1.09×), and
the code 5.7% shorter.

## The change

A loop tested its condition at the top and jumped back to the test after
each pass. Now the condition's code is copied after the body and jumps back
to the body while the condition holds:

```
before                               after
0011 JGE 6, i, N                     0011 JGE 6, i, N
0012 SHR t, i, 3                     0012 SHR t, i, 3
0013 XOR u, i, t                     0013 XOR u, i, t
0014 ADD s, s, u                     0014 ADD s, s, u
0015 INC i                           0015 INC i
0016 JMP -5                          0016 JLS -4, i, N
```

`micro_int`'s loop went from 6 instructions a pass to 5; it was 9 before
step 1.

- **`EmitLoopEndTest`** (`Process.h`), used by `for` and `while`, copies
  the condition's code. The copy keeps the call links and source lines of
  the originals. The code's jumps are relative and stay inside it, or land
  at its end, where the copy has the jump back. The jump back is the
  opposite of the top one:
  - `JGE` becomes `JLS`, and so on for the other int forms;
  - `FJNLS` becomes `FJLS`: six new float instructions, `FJLS FJGR FJLE
    FJGE FJEQ FJNE`, which jump if the comparison holds;
  - `JMPZ` becomes `JMPNZ`.
- **Not rotated**, the loop jumping back to the top as before:
  - a condition longer than 24 instructions;
  - one holding `INT`, `SWITCH`, `CASE`, `RET`, `NRET` or `FIN` (none
    comes from an expression; this is a guard);
  - `for(;;)`, `while(1)`;
  - everything with `-noopt`.
- `continue` in `while` goes to the test at the end; in `for` it goes to the
  step, as before.
- **VM** (`Interpret.h`): six handlers. **JS generator** (`JSGen.h`): the
  same four places as for step 2.

## Timings

Four builds with `build_opt.sh`'s flags and `USE_DISPATCH`, g++ 13.3,
i7-1355U:
- **before:** `df04b0f`, before the peephole work;
- **step 1:** `e821dad`, unused values left out;
- **step 2:** `a413724`, fused compare and jump;
- **step 3:** step 2 with this change.

`./run.py -n 11` for the VM and `./run.py --js -n 7` for Node, the builds in
turn. Ratios are of **medians**. Raw times and instruction counts:
`report_loop_end_test.json`.

### VM

| program | before, s | step 1, s | step 2, s | step 3, s | step 3 vs step 2 | step 3 vs before |
|---|---|---|---|---|---|---|
| `micro_int` | 1.874 | 1.536 | 1.313 | 1.280 | 1.03× | 1.46× |
| `micro_float` | 0.989 | 0.972 | 0.835 | 0.808 | 1.03× | 1.22× |
| `micro_call` | 0.594 | 0.565 | 0.518 | 0.501 | 1.03× | 1.18× |
| `micro_array` | 0.992 | 0.955 | 0.878 | 0.844 | 1.04× | 1.18× |
| `out_music` | 5.417 | 5.353 | 5.366 | 5.342 | 1.00× | 1.01× |
| `dragon` | 0.402 | 0.393 | 0.380 | 0.381 | 1.00× | 1.05× |
| `primes` | 0.114 | 0.114 | 0.099 | 0.096 | 1.03× | 1.19× |
| `primes_modulo` | 0.005 | 0.005 | 0.005 | 0.004 | 1.02× | 1.17× |
| `antiprime` | 3.113 | 3.113 | 2.504 | 2.356 | 1.06× | 1.32× |
| `jm_muller_fixed` | 5.488 | 5.010 | 4.525 | 4.405 | 1.03× | 1.25× |
| `sqrt_2_ratapprox_fixed` | 2.891 | 2.692 | 2.423 | 2.380 | 1.02× | 1.21× |
| `factorial_fixed` | 0.849 | 0.795 | 0.738 | 0.719 | 1.03× | 1.18× |
| `pi_fixed` | 0.687 | 0.644 | 0.577 | 0.568 | 1.02× | 1.21× |
| `fib_fixed` | 0.528 | 0.507 | 0.468 | 0.455 | 1.03× | 1.16× |
| `sqrt_fixed` | 0.230 | 0.216 | 0.193 | 0.191 | 1.01× | 1.20× |
| `pi_c` | 0.018 | 0.016 | 0.015 | 0.014 | 1.02× | 1.27× |
| `simple_fractal` | 0.005 | 0.005 | 0.005 | 0.005 | 1.00× | 1.01× |
| `sierpinski` | 0.003 | 0.003 | 0.003 | 0.003 | 1.00× | 1.04× |
| `pi_naive` | 0.003 | 0.003 | 0.003 | 0.003 | 1.00× | 1.02× |

Geometric means of the medians, each step against the one before:

| | step 1 | step 2 | step 3 | all three |
|---|---|---|---|---|
| all 19 | 1.053× | 1.090× | 1.021× | **1.171×** |
| 13 longer than 0.2 s | 1.059× | 1.106× | 1.025× | **1.199×** |

**Why so little:** `micro_int` loses one instruction in six but gains only
3%. A `JMP` is the cheapest instruction in the VM. It has no operands to
look up, and with computed-goto dispatch the jump to its handler is
predicted well. The instructions that remain do the operand lookups, which
is where the time goes. Step 4 (constants inside instructions) or
pre-decoding would address that.

### JS backend (Node)

`out_music` is left out, as before: it can't run under Node.

| program | before, s | step 1, s | step 2, s | step 3, s | step 3 vs step 2 | step 3 vs before |
|---|---|---|---|---|---|---|
| `micro_int` | 0.455 | 0.466 | 0.466 | 0.489 | 0.95× | 0.93× |
| `micro_float` | 0.845 | 0.811 | 0.489 | 0.491 | 1.00× | 1.72× |
| `micro_call` | 0.537 | 0.542 | 0.548 | 0.537 | 1.02× | 1.00× |
| `micro_array` | 0.530 | 0.562 | 0.560 | 0.546 | 1.03× | 0.97× |
| `dragon` | 1.151 | 1.121 | 1.089 | 1.108 | 0.98× | 1.04× |
| `primes` | 0.283 | 0.272 | 0.257 | 0.254 | 1.01× | 1.11× |
| `primes_modulo` | 0.185 | 0.185 | 0.183 | 0.182 | 1.00× | 1.02× |
| `antiprime` | 1.725 | 1.725 | 1.783 | 1.772 | 1.01× | 0.97× |
| `jm_muller_fixed` | 4.098 | 3.935 | 3.672 | 3.428 | 1.07× | 1.20× |
| `sqrt_2_ratapprox_fixed` | 2.306 | 2.212 | 2.079 | 1.951 | 1.07× | 1.18× |
| `factorial_fixed` | 0.962 | 0.954 | 0.940 | 0.924 | 1.02× | 1.04× |
| `pi_fixed` | 0.746 | 0.721 | 0.515 | 0.655 | 0.79× | 1.14× |
| `fib_fixed` | 0.692 | 0.701 | 0.676 | 0.658 | 1.03× | 1.05× |
| `sqrt_fixed` | 0.422 | 0.415 | 0.401 | 0.392 | 1.02× | 1.07× |
| `pi_c` | 0.229 | 0.224 | 0.221 | 0.221 | 1.00× | 1.04× |
| `simple_fractal` | 0.199 | 0.198 | 0.199 | 0.201 | 0.99× | 0.99× |
| `sierpinski` | 0.147 | 0.147 | 0.148 | 0.147 | 1.00× | 1.00× |
| `pi_naive` | 0.146 | 0.146 | 0.145 | 0.145 | 1.00× | 1.00× |

| | step 1 | step 2 | step 3 | all three |
|---|---|---|---|---|
| all 18 | 1.009× | 1.065× | 0.997× | **1.072×** |
| 14 longer than 0.2 s | 1.012× | 1.083× | 0.997× | **1.092×** |

- **`micro_int` 0.95×** is real: all seven step-3 runs (0.487–0.490 s) are
  slower than all seven step-2 runs (0.464–0.468 s). The generated loop does
  less: the jump back lands on the loop's own block, so the `switch` on
  `ip` runs once a pass instead of twice. It is V8 that compiles this shape
  a little worse.
- **`pi_fixed`** has two clusters of times under Node, about 0.47 s and
  0.68 s, for any build. Step 2's median fell into the fast one (four runs
  of seven), step 3's into the slow one. That is V8's tiering, not this
  change.
- **`jm_muller_fixed` and `sqrt_2_ratapprox_fixed`** gain 1.07×.

## Code size

VM instructions in `Scinc -asm` of 119 test programs. Left out are
`assign_chain` and `comma`, which the build before step 1 can't compile.

| folder | programs | before | step 1 | step 2 | step 3 | step 3 vs step 2 | step 3 vs before |
|---|---|---|---|---|---|---|---|
| `claude/perf_suite` | 19 | 7,792 | 7,528 | 7,125 | 7,188 | +0.9% | −7.8% |
| `claude/tests` | 20 | 49,853 | 48,641 | 46,176 | 47,120 | +2.0% | −5.5% |
| `tests` | 80 | 8,857 | 8,646 | 8,390 | 8,412 | +0.3% | −5.0% |
| **total** | 119 | 66,502 | 64,815 | 61,691 | 62,720 | **+1.7%** | **−5.7%** |

A loop with a short condition grows by the condition minus the `JMP` it
saves. `simple_fractal` grows most among the suite programs, 66 → 75: the
condition of its inner loop, `(iter < 11) && (x0 * x0 + y0 * y0 <= 4)`, is
10 instructions, and the copy replaces one `JMP`.

## Checks

- **New test** `claude/tests/loop_end_test.cpp`: covers
  - calls in conditions, counted to show the condition runs once per test;
  - side effects (`while(n++<5)`);
  - `&&`, `||` and `?:`;
  - `continue` and `break`;
  - `while(*p)`;
  - float conditions, with a NaN;
  - nested loops, loops that never run, `for(;;)`;
  - a condition too long to copy;
  - loops inside a `switch`, whose code moves after it's built.

  g++, the step-2 build, the new one, `-noopt` and Node print the same. In
  its code, 23 loops test at the end and 2 jump back to the top: the
  `for(;;)` and the long condition.
- **Earlier tests:** `cond_jump`, `unused_values`, `comma` and
  `assign_chain` print the same with g++, both builds, `-noopt` and Node.
- **VM output:** 122 programs (the 117 of `js_check.py` and the five tests)
  print the same with the step-2 build and the new one.
- **JS:** `js_check.py` on the 117 programs, `cond_jump` and
  `loop_end_test`: all the same, except `files_js`, which counts its runs in
  a file. In fresh folders it prints the same with both.
- **Regression suite** (`examples/tests/test.py`): 77 OK; the known three
  (`macro`, `seqpoint`, `sizeof`) fail.
- **Warnings:** the same as before the change.

## Whether to keep it

The VM gain is small but consistent: no program longer than 0.2 s is slower,
and most gain 2–6%. The JS backend doesn't gain, and `micro_int` there
loses 5%. If that matters, rotate the loops for the VM only: the JS
generator would then need the loops unrotated, or the compiler would have to
know which backend it is compiling for. The simpler choice is to keep it
for both.

## Next

- **Constants inside instructions** (§6.1 step 4): cuts the operand lookups
  that most instructions do, which is where the VM spends its time.
- **Pre-decoded threaded code:** removes operand decoding altogether. The
  largest remaining VM step.
