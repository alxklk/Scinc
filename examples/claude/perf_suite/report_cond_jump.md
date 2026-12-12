# Fused compare and jump, and both peephole steps together (2026-12-06)

**Result:** step 2 of the peephole list (`INTERPRETER_RECOMMENDATIONS.md`
§6.1 in the interpreter's source) makes the VM **1.09× faster** than step 1
over the 19 suite programs (1.11× over the 13 longer than 0.2 s). With step 1
(`report_unused_values.md`), the VM is **1.14× faster** than before the
peephole work (**1.17×** over the long ones). The JS backend gains 1.05×
from this step and 1.06× from both. All programs print the same with all
three builds.

## The change

Conditions of `if`, `while` and `for` that end in a comparison compiled to
two instructions: the comparison stored 0 or 1 in a temporary, and `JMPZ`
tested it. Now the comparison is the jump:

```
before                               after
LS   rsp[-20], rsp[-24], glob[24]    JGE  6, rsp[-24], glob[24]
JMPZ 6, rsp[-20]
```

`micro_int`'s loop (`for(int i=0;i<100000000;i++) s+=i^(i>>3);`) went from
7 instructions a pass to 6; before step 1 it was 9.

- **12 new instructions**, `"i%%"` (jump offset, two operands):
  - int `JLS JGR JLE JGE JEQ JNE` jump if the comparison holds; the compiler
    uses the opposite of the condition's comparison;
  - float `FJNLS FJNGR FJNLE FJNGE FJNEQ FJNNE` jump if it does *not* hold,
    so a NaN goes the same way as with `FLS` + `JMPZ` (`!(a<b)` is not
    `a>=b` for NaN).
- **Compiler** (`Process.h`, `EmitJumpIfFalse`): used for `if`, `while` and
  `for`. It turns the last instruction into the jump only when:
  - it is a comparison into the temporary that holds the condition (not
    into a variable, as in `if(c=a<b)`);
  - no jump inside the condition lands right after it. `&&`, `||` and `?:`
    jump to the end of their code, where `JMPZ` would be;
  - optimizations are on: `-noopt` keeps `LS` + `JMPZ`.
- **VM** (`Interpret.h`): 12 handlers. **JS generator** (`JSGen.h`): operand
  types, the stack-pointer walk, block starts and the code
  (`if(a<b){ip=...}`). The disassembler prints them from `COP_LIST`.
- **Not changed:** the JIT (`-jit`, work in progress; it has no `JMPZ`
  either) and `CMDFuncs.h`, which nothing calls.

Conditions made of `&&` or `||` kept `JMPZ`: their code ended with `LAND`,
which turns the last value into 0 or 1. So do `while(z)` and `if(!s)`.
(Since 2026-12-09 `&&` and `||` on top of a condition jump on each
comparison, see the follow-ups.)

## Timings

Three builds, each with `build_opt.sh`'s flags and `USE_DISPATCH`, g++ 13.3,
i7-1355U:
- **before:** `df04b0f`, before the peephole work;
- **step 1:** `e821dad`, with unused values left out (and the comma and
  `?:` fixes);
- **fused:** step 1 with this change.

`./run.py -n 11` for the VM and `./run.py --js -n 7` for Node, the builds in
turn. Some runs were again up to 30% faster than the rest for any build, so
the ratios are of **medians**. Raw times: `report_cond_jump.json`.

### VM

| program | before, s | step 1, s | fused, s | step 1 vs before | fused vs step 1 | fused vs before |
|---|---|---|---|---|---|---|
| `micro_int` | 1.874 | 1.536 | 1.313 | 1.22× | 1.17× | 1.43× |
| `micro_float` | 0.989 | 0.973 | 0.835 | 1.02× | 1.16× | 1.18× |
| `micro_call` | 0.594 | 0.565 | 0.518 | 1.05× | 1.09× | 1.15× |
| `micro_array` | 0.992 | 0.955 | 0.879 | 1.04× | 1.09× | 1.13× |
| `out_music` | 5.424 | 5.372 | 5.353 | 1.01× | 1.00× | 1.01× |
| `dragon` | 0.400 | 0.393 | 0.381 | 1.02× | 1.03× | 1.05× |
| `primes` | 0.114 | 0.114 | 0.099 | 1.00× | 1.16× | 1.16× |
| `primes_modulo` | 0.005 | 0.005 | 0.005 | 1.04× | 1.08× | 1.12× |
| `antiprime` | 3.117 | 3.114 | 2.503 | 1.00× | 1.24× | 1.25× |
| `jm_muller_fixed` | 5.484 | 5.007 | 4.524 | 1.10× | 1.11× | 1.21× |
| `sqrt_2_ratapprox_fixed` | 2.886 | 2.703 | 2.422 | 1.07× | 1.12× | 1.19× |
| `factorial_fixed` | 0.844 | 0.793 | 0.737 | 1.06× | 1.08× | 1.15× |
| `pi_fixed` | 0.688 | 0.644 | 0.576 | 1.07× | 1.12× | 1.20× |
| `fib_fixed` | 0.528 | 0.508 | 0.469 | 1.04× | 1.08× | 1.13× |
| `sqrt_fixed` | 0.231 | 0.216 | 0.193 | 1.07× | 1.12× | 1.20× |
| `pi_c` | 0.018 | 0.016 | 0.015 | 1.16× | 1.04× | 1.21× |
| `simple_fractal` | 0.005 | 0.005 | 0.005 | 1.01× | 1.00× | 1.02× |
| `sierpinski` | 0.003 | 0.003 | 0.003 | 1.03× | 0.99× | 1.02× |
| `pi_naive` | 0.003 | 0.003 | 0.003 | 1.02× | 0.99× | 1.01× |

Geometric means of the medians:

| | step 1 vs before | fused vs step 1 | fused vs before |
|---|---|---|---|
| all 19 | 1.053× | 1.086× | **1.144×** |
| 13 longer than 0.2 s | 1.057× | 1.107× | **1.170×** |

- **This step helps almost every program**, unlike step 1: nearly every
  loop and `if` ends in a comparison. `antiprime`, mostly `%` and
  comparisons, gains 1.24× here and nothing from step 1.
- **`micro_int`** gains 1.17×, as expected from 7 → 6 instructions.
- **`out_music`** doesn't change: its time goes into float arithmetic and
  calls into natives, not conditions.
- The five programs under 25 ms show mostly startup time.

### JS backend (Node)

`out_music` is left out: it can't run under Node (no `CSound::snd_out_buf`
in the console runtime), so its "time" is the time to fail.

| program | before, s | step 1, s | fused, s | step 1 vs before | fused vs step 1 | fused vs before |
|---|---|---|---|---|---|---|
| `micro_int` | 0.459 | 0.466 | 0.465 | 0.98× | 1.00× | 0.99× |
| `micro_float` | 0.845 | 0.811 | 0.488 | 1.04× | 1.66× | 1.73× |
| `micro_call` | 0.536 | 0.540 | 0.548 | 0.99× | 0.99× | 0.98× |
| `micro_array` | 0.530 | 0.562 | 0.561 | 0.94× | 1.00× | 0.94× |
| `dragon` | 1.170 | 1.128 | 1.091 | 1.04× | 1.03× | 1.07× |
| `primes` | 0.283 | 0.272 | 0.257 | 1.04× | 1.06× | 1.10× |
| `primes_modulo` | 0.185 | 0.185 | 0.183 | 1.00× | 1.01× | 1.01× |
| `antiprime` | 1.726 | 1.726 | 1.786 | 1.00× | 0.97× | 0.97× |
| `jm_muller_fixed` | 4.097 | 3.935 | 3.672 | 1.04× | 1.07× | 1.12× |
| `sqrt_2_ratapprox_fixed` | 2.303 | 2.213 | 2.080 | 1.04× | 1.06× | 1.11× |
| `factorial_fixed` | 0.980 | 0.950 | 0.931 | 1.03× | 1.02× | 1.05× |
| `pi_fixed` | 0.745 | 0.723 | 0.686 | 1.03× | 1.05× | 1.09× |
| `fib_fixed` | 0.692 | 0.699 | 0.680 | 0.99× | 1.03× | 1.02× |
| `sqrt_fixed` | 0.423 | 0.415 | 0.402 | 1.02× | 1.03× | 1.05× |
| `pi_c` | 0.229 | 0.224 | 0.221 | 1.02× | 1.02× | 1.04× |
| `simple_fractal` | 0.199 | 0.198 | 0.198 | 1.01× | 1.00× | 1.00× |
| `sierpinski` | 0.148 | 0.148 | 0.147 | 1.00× | 1.00× | 1.00× |
| `pi_naive` | 0.146 | 0.146 | 0.146 | 1.00× | 1.00× | 1.00× |

Geometric means of the medians:

| | step 1 vs before | fused vs step 1 | fused vs before |
|---|---|---|---|
| all 18 | 1.012× | 1.048× | **1.061×** |
| 14 longer than 0.2 s | 1.015× | 1.061× | **1.077×** |

- **`micro_float` 1.66×:** in the step-1 JS the loop's temporary at
  `rsp[-40]` stayed in memory (`memdv.setFloat64(reg_sp-40, ...)`). The
  slot also held the int 0/1 of `y>10`, and the generator turns a slot into
  a JS local only when it holds one type. With the comparison fused, nothing
  writes an int there, and the slot became the local `d5`. Other programs
  can gain the same way where a temporary held both a float and a
  comparison's result.
- **Elsewhere** V8 already joined compare and branch, so the gains are
  small. `micro_array` 0.94× and `antiprime` 0.97× are within the noise of
  these runs: step 1 didn't change their JS, and `micro_array` already
  showed 0.94× for step 1.

## Checks

- **New test** `claude/tests/cond_jump.cpp`: every int and float comparison
  in `if`, `if-else`, `while` and `for`; `&&`, `||`, `?:`, an assigned
  comparison; operands through arrays, pointers, struct members, a call;
  `break`, `continue`, nested loops. g++, the step-1 build, the new one,
  `-noopt` and Node print the same. In its code, 36 conditions are fused, and
  the 13 `JMPZ` left are the `&&`/`||`, `?:`-branch, assigned and
  no-comparison cases.
- **VM output:** the 117 programs of `js_check.py` and the tests
  `cond_jump`, `unused_values`, `assign_chain` and `comma` print the same
  with the step-1 build and the new one (121 programs).
- **JS:** `js_check.py` with both generators on the same 117 programs and
  `cond_jump`: all the same, except `files_js`, which counts its runs in a
  file. Run in fresh folders, it prints the same with both.
- **Regression suite** (`examples/tests/test.py`): 77 OK; the known three
  (`macro`, `seqpoint`, `sizeof`) fail.
- **Warnings:** the same as before the change.

## Next

- **Test at the bottom of loops** (§6.1 step 3): `body; INC i; JLS i, N,
  body`, without the `JMP` back to the test. `micro_int` 6 → 5. The int
  jump-if-true instructions are ready for it; float loops would need
  jump-if-true float forms too.
- **Seen in `cond_jump`'s code:**
  - `&&` and `||` end with `LAND x, y, y`, only to make 0 or 1 before a
    jump. A condition could jump on each part instead. Done 2026-12-09
    (TODOFIX #66, `claude/tests/cond_jumps.cpp`): `cond_jump`'s `JMPZ`
    went from 13 to 6, and its `LAND`s are gone.
  - `LNOT t, s` + `JMPZ t` could be `JMPNZ s`.
  - The condition of `?:` still uses compare + `JMPZ`.
- **Constants in instructions** (§6.1 step 4).
