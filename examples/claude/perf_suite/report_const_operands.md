# Constants read from the literal pool (2026-12-06)

**Question:** which instructions would gain from a form with the constant
inside the instruction (`ADDC t, i, 3` instead of `ADD t, i, glob[24]`,
`INTERPRETER_RECOMMENDATIONS.md` §6.1 step 4 in the interpreter's source)?

**Result:** about **20% of all executed VM instructions read a constant
from the literal pool** (19.9% over 114 programs, 23.8% over the perf suite).
The constant is almost always the second operand. Fifteen instructions cover
91% of those reads:
- the compare-and-jumps `JGEC JNEC JEQC JLSC JLEC JGRC`;
- `SUBC ADDC DIVC ANDC MULC SHRC MODC`;
- `FMULC FDIVC`.

## How it was measured

A counter in the profiling build (`-DSCINC_PROF` instead of
`-DUSE_DISPATCH`; `WriteConstOperands` in `Scinc.cpp`). With
`SCINC_PROF=file`, Scinc writes, besides the profile, `file.consts`: one
line for each instruction that reads a constant from the pool (its address
in `numConstBase`…`numConstEnd`), executed or not. Each line has the number
of executions, the operand that is the constant, int or float, the value,
and whether it fits a 4-byte field (for a float: `(double)(float)v==v`).

Programs: the 117 of `js_check.py` (the perf suite, `claude/tests`,
`tests`), each run from a copy of the examples. Three window programs
(`circles`, `soft_fill`, `soft_stroke`) crashed in `XCreateWindow`, since
the run had no X display, and are left out: 114 programs. The build includes
the float-literal fix in `Lexx.h` (literals parsed as doubles), so 0.999 and
0.001 count as not fitting.

"Executed" counts are dominated by the long programs (`jm_muller_fixed`,
`out_music`, `sqrt_2_ratapprox_fixed`, `antiprime`); "in the code" counts
every instruction once.

## perf suite: 19 programs, 8,459,289,641 instructions executed, 2,011,410,212 (23.8%) read a pool constant; 664 such instructions in the code
| instruction | executed | % of all executed | in the code | constant is 2nd / 1st / both (executed) | float not fitting (executed) |
|---|---|---|---|---|---|
| `SUB` | 260,004,599 | 3.07% | 81 | 100 / 0 / 0% | – |
| `JLS` | 255,532,424 | 3.02% | 20 | 100 / 0 / 0% | – |
| `DIV` | 251,980,864 | 2.98% | 30 | 100 / 0 / 0% | – |
| `FMUL` | 223,571,716 | 2.64% | 20 | 100 / 0 / 0% | 59% |
| `JGE` | 219,125,790 | 2.59% | 132 | 100 / 0 / 0% | – |
| `ADD` | 184,219,933 | 2.18% | 115 | 100 / 0 / 0% | – |
| `JNE` | 179,175,359 | 2.12% | 86 | 100 / 0 / 0% | – |
| `SHR` | 100,051,241 | 1.18% | 7 | 100 / 0 / 0% | – |
| `FDIV` | 96,038,521 | 1.14% | 14 | 100 / 0 / 0% | 6% |
| `MOD` | 94,247,728 | 1.11% | 16 | 100 / 0 / 0% | – |
| `I2F` | 50,282,925 | 0.59% | 17 | 0 / 100 / 0% | – |
| `AND` | 50,022,000 | 0.59% | 5 | 100 / 0 / 0% | – |
| `JLE` | 18,260,326 | 0.22% | 45 | 100 / 0 / 0% | – |
| `FSUB` | 10,004,196 | 0.12% | 3 | 0 / 100 / 0% | 0% |
| `FJNLS` | 10,004,000 | 0.12% | 1 | 100 / 0 / 0% | 100% |
| `MUL` | 7,014,814 | 0.08% | 58 | 100 / 0 / 0% | – |
| `JEQ` | 1,572,861 | 0.02% | 1 | 100 / 0 / 0% | – |
| `JGR` | 284,399 | 0.00% | 3 | 100 / 0 / 0% | – |
| `LS` | 13,825 | 0.00% | 7 | 100 / 0 / 0% | – |
| `EQ` | 2,604 | 0.00% | 2 | 100 / 0 / 0% | – |
| `FADD` | 87 | 0.00% | 1 | 100 / 0 / 0% | 0% |

## all programs: 114 programs, 19,785,984,641 instructions executed, 3,946,195,358 (19.9%) read a pool constant; 5440 such instructions in the code
| instruction | executed | % of all executed | in the code | constant is 2nd / 1st / both (executed) | float not fitting (executed) |
|---|---|---|---|---|---|
| `JGE` | 809,598,107 | 4.09% | 622 | 100 / 0 / 0% | – |
| `JNE` | 492,977,176 | 2.49% | 818 | 100 / 0 / 0% | – |
| `SUB` | 334,007,647 | 1.69% | 595 | 97 / 3 / 0% | – |
| `JEQ` | 282,658,692 | 1.43% | 215 | 100 / 0 / 0% | – |
| `JLS` | 282,164,235 | 1.43% | 177 | 100 / 0 / 0% | – |
| `ADD` | 260,861,875 | 1.32% | 718 | 99 / 1 / 0% | – |
| `DIV` | 258,921,559 | 1.31% | 109 | 100 / 0 / 0% | – |
| `AND` | 247,949,737 | 1.25% | 287 | 100 / 0 / 0% | – |
| `FMUL` | 224,728,824 | 1.14% | 39 | 99 / 1 / 0% | 59% |
| `MUL` | 155,904,705 | 0.79% | 425 | 88 / 12 / 0% | – |
| `SHR` | 124,689,122 | 0.63% | 87 | 100 / 0 / 0% | – |
| `FDIV` | 102,477,065 | 0.52% | 22 | 100 / 0 / 0% | 11% |
| `MOD` | 94,372,687 | 0.48% | 59 | 100 / 0 / 0% | – |
| `I2F` | 61,295,222 | 0.31% | 32 | 0 / 100 / 0% | – |
| `EQ` | 60,529,388 | 0.31% | 367 | 100 / 0 / 0% | – |
| `JLE` | 52,909,073 | 0.27% | 276 | 100 / 0 / 0% | – |
| `JGR` | 30,237,595 | 0.15% | 57 | 100 / 0 / 0% | – |
| `SHL` | 16,419,539 | 0.08% | 37 | 100 / 0 / 0% | – |
| `FSUB` | 10,004,197 | 0.05% | 4 | 0 / 100 / 0% | 0% |
| `FJNLS` | 10,004,000 | 0.05% | 1 | 100 / 0 / 0% | 100% |
| `NE` | 8,941,261 | 0.05% | 109 | 100 / 0 / 0% | – |
| `FADD` | 7,602,809 | 0.04% | 17 | 100 / 0 / 0% | 0% |
| `LS` | 7,450,529 | 0.04% | 94 | 100 / 0 / 0% | – |
| `GR` | 4,611,076 | 0.02% | 52 | 100 / 0 / 0% | – |
| `GE` | 3,792,950 | 0.02% | 120 | 100 / 0 / 0% | – |
| `LE` | 1,086,204 | 0.01% | 49 | 100 / 0 / 0% | – |
| `OR` | 80 | 0.00% | 47 | 100 / 0 / 0% | – |
| `FLS` | 3 | 0.00% | 3 | 100 / 0 / 0% | 100% |
| `XOR` | 1 | 0.00% | 1 | 100 / 0 / 0% | – |
| `FGR` | 0 | 0.00% | 1 | 0 / 0 / 0% | 0% |

| program | executed | with a pool constant |
|---|---|---|
| `antiprime` | 953,046,278 | 33.3% |
| `dragon` | 92,231,725 | 14.2% |
| `factorial_fixed` | 270,533,553 | 19.2% |
| `fib_fixed` | 198,827,542 | 15.4% |
| `jm_muller_fixed` | 2,085,964,137 | 21.6% |
| `micro_array` | 450,520,015 | 18.2% |
| `micro_call` | 260,000,015 | 15.4% |
| `micro_float` | 314,999,500 | 50.0% |
| `micro_int` | 600,000,015 | 33.3% |
| `out_music` | 1,705,945,864 | 20.5% |
| `pi_c` | 4,524,016 | 25.0% |
| `pi_fixed` | 265,570,282 | 21.0% |
| `pi_naive` | 839 | 20.7% |
| `primes` | 39,772,278 | 10.0% |
| `primes_modulo` | 396,962 | 20.2% |
| `sierpinski` | 29,345 | 26.2% |
| `simple_fractal` | 307,815 | 18.4% |
| `sqrt_2_ratapprox_fixed` | 1,129,393,832 | 21.2% |
| `sqrt_fixed` | 87,225,628 | 21.5% |

## What this shows

- **Compare-and-jumps with a constant are the biggest group:** 9.9% of all
  executed instructions (`JGE` 4.1%, `JNE` 2.5%, `JEQ` 1.4%, `JLS` 1.4%).
  Loop limits and `x != 0`-style tests.
- **Int arithmetic** with a constant: 7.5% (`SUB ADD DIV AND MUL SHR MOD`).
  `DIV` and `MOD` by a constant are frequent in the fixed-point programs.
- **The constant is the second operand** in nearly all cases. First-operand
  constants: `MUL` 12% (commutative: swap them), `SUB` 3%, `ADD` 1%,
  `FSUB` (10M executions, all of one `1.0 - x`-style expression). Reversed
  instructions (`RSUBC`, `FRSUBC`, `FRDIVC`) would gain little.
- **Floats:** `FMUL` by a constant is 1.1% of executions, but 59% of those
  constants don't fit a 4-byte float (0.999, 0.001). `FDIV`: 0.5%, 11% not
  fitting. So `FMULC` and `FDIVC` cover about 0.9%.
- **Rare:** compares that produce 0/1 (`EQ` 0.31%, the rest under 0.05%),
  `SHL`, `OR`, `XOR`, `FADD`, float compares. Not worth instructions of
  their own.
- **`I2F` of a constant: 0.31%.** `if(y>10)` with a float `y` converts the
  int literal 10 to float on every pass (30M times in `micro_float`). The
  compiler could convert it once, at compile time: no new instruction
  needed.

## What it may gain

The 15 instructions would change 18% of executed instructions, saving each
one address calculation and one memory read. That is less than removing the
instruction: step 3 (loop end tests) removed a whole `JMP` per pass of
`micro_int` and gained 3%. A guess for step 4 is 2–5% on the VM, not
measured. The JS backend already writes pool constants as literals, so it
would not gain.

## Implemented (2026-12-06)

The fifteen forms are in the interpreter: `ADDC SUBC MULC DIVC MODC ANDC
SHRC`, `FMULC FDIVC` and `JLSC JGRC JLEC JGEC JEQC JNEC`.
- **`ProcessConstOperands`** (`Process.h`) runs once over the finished code,
  at the end of `ProcessFile`, for the VM only and not with `-noopt`. An
  instruction whose second operand is a pool constant becomes its `C` form
  in place, with `sr1s=SEG_IMMI` and the value in `sr1o` (a float's 32 bits
  for `FMULC`/`FDIVC`). One instruction for one: no jump, call link or
  source line moves.
- `ADD MUL AND` with the constant first, and `FMUL` when its constant fits,
  get their operands swapped.
- **VM** (`Interpret.h`): fifteen handlers. **`-asm`** prints `FMULC` and
  `FDIVC` constants as floats. **JS generator:** unchanged output; it lists
  the forms as never reached.
- **Test:** `claude/tests/const_operands.cpp`.

### Code

All 337 `.cpp` files of `examples/` outside `claude/opengl` compiled with
`-asm` by both builds: the same number of instructions (1,950,863), 11.0% of
them now `C` forms, and every other line identical. Most common: `ANDC`
48,892, `ADDC` 39,955, `JNEC` 26,787, `SHRC` 21,584, `JGEC` 17,128.

### Timings

Two builds with `build_opt.sh`'s flags and `USE_DISPATCH`: **before** is
HEAD `a413724` with the uncommitted `Lexx.h` literal fix, **after** adds
this change. `./run.py -n 11`, ratios of medians, raw times in
`report_const_operands.json`.

| program | before, s | after, s | after vs before |
|---|---|---|---|
| `micro_int` | 1.313 | 1.246 | 1.05× |
| `micro_float` | 0.835 | 0.828 | 1.01× |
| `micro_call` | 0.520 | 0.491 | 1.06× |
| `micro_array` | 0.883 | 0.830 | 1.06× |
| `out_music` | 5.371 | 5.485 | 0.98× |
| `dragon` | 0.383 | 0.380 | 1.01× |
| `primes` | 0.099 | 0.099 | 1.00× |
| `primes_modulo` | 0.005 | 0.004 | 1.06× |
| `antiprime` | 2.502 | 2.235 | 1.12× |
| `jm_muller_fixed` | 4.483 | 4.148 | 1.08× |
| `sqrt_2_ratapprox_fixed` | 2.409 | 2.248 | 1.07× |
| `factorial_fixed` | 0.733 | 0.698 | 1.05× |
| `pi_fixed` | 0.574 | 0.539 | 1.06× |
| `fib_fixed` | 0.467 | 0.443 | 1.05× |
| `sqrt_fixed` | 0.192 | 0.181 | 1.07× |
| `pi_c` | 0.014 | 0.014 | 1.04× |
| `simple_fractal` | 0.004 | 0.004 | 1.02× |
| `sierpinski` | 0.003 | 0.003 | 1.02× |
| `pi_naive` | 0.003 | 0.003 | 1.04× |

Geometric mean: **1.045×** over all 19, **1.051×** over the 12 longer than
0.2 s.

- **The fixed-point programs and `antiprime` gain 5–12%:** they divide, mask
  and compare against constants in their inner loops.
- **`micro_int` 1.05×:** its base times are spread (1.196–1.314 s), so
  treat it as about 5%.
- **`out_music` 0.98×:** consistently a little slower (5.30–5.47 against
  5.40–5.50 s). Its hot code is float, where few constants fit a 32-bit
  float. A likely cause is that the larger handler table moved code around.
  I didn't confirm this.

### Checks

- **VM output:** 122 programs print the same with both builds.
- **Generated JS:** byte-identical for 118 programs.
- **`const_operands.cpp`:** g++, both builds, `-noopt` and Node print the
  same.
- **Regression suite:** 75 pass. Besides the known `macro`, `seqpoint`
  and `sizeof`, `bignum` and `comp_asgn` now fail with **both** builds: they
  come from the `Lexx.h` literal fix, not from this change. Their `float`
  literals used to be rounded to 32 bits, which matched g++'s `float` by
  accident. With `float` replaced by `double`, g++ prints what Scinc does.
- **Warnings:** the same 14 as before.
