# Copy removal and NRVO (2026-12-12)

`ProcessCopyOpt` (`Process.h`, scinc-lang; TODOFIX #82) removes the copies
of return values and temporaries. It runs once before inlining (with NRVO)
and once after it. How it works, with listings:
[`../../../OPTIMIZATIONS.md`](../../../OPTIMIZATIONS.md). `-rvo=0` turns it
off.

Three builds:
- **base:** before inlining.
- **inl:** inlining only (yesterday's build).
- **rvo:** inlining plus copy removal (today's).

## Checks

The new build against the inlining-only one, comparing stdout and exit
code:

- **Tests:** the 135 programs of `examples/tests` and `examples/claude/tests`,
  in the VM, with `-native` and with `-js` under Node. 133 are the same in
  each mode; the other two print timings or depend on the files present.
  Copies were removed in 89 of them.
- **`claude/tests/return_copies.cpp`** (new): the cases where removing a
  copy could go wrong. It gives the same output as g++, with and without
  `-inline=0`.
- **Emulators:**
  - **ZX Spectrum** (boot, typing, 1200 frames) and **C64** (a BASIC loop,
    1500 frames): identical screenshots and identical raw sound (18 and
    23 MB).
  - **PC/XT, AT 286, AT 386** (FreeDOS and BIOS boots, `-d`): identical
    screens and CPU registers.
- **t2fc and tvdemo:** 26 tmux screens are identical. The 10 graphic builds
  give pixel-identical screenshots. The `-js` pages print the same.

## Instructions executed

A profiling build (`SCINC_PROF`), inlining on, `-rvo=0` against the default:

| program | `-rvo=0` | default | |
|---|---|---|---|
| `micro_call` | 180,000,015 | 100,000,015 | −44% |
| `out_music` | 1,545,876,858 | 1,283,775,899 | −17% |
| `dragon` | 83,974,549 | 77,159,191 | −8% |
| `factorial_fixed` | 268,162,071 | 266,946,352 | −0.5% |
| `fib_fixed`, `pi_fixed`, `jm_muller_fixed`, `sqrt_2_ratapprox_fixed` | | | −0.1 to −0.2% |
| `micro_float` | 314,999,500 | 314,999,500 | 0 |

## Times

`run.py -n 5` (JS `-n 7`, the outliers again with `-n 11`). Each entry is
the median in seconds, then the speed-up against base. The machine was busy
during this run, so best-of times jumped around (up to ±20% on programs
whose medians agree). Medians are what to compare.

| program | VM base | VM rvo | `-native` base | `-native` rvo | JS base | JS rvo |
|---|---|---|---|---|---|---|
| `micro_call` | 0.494 | 0.198 **2.5×** (inl 1.5×) | 0.462 | 0.036 **12.8×** (inl 7.7×) | 0.548 | 0.209 **2.6×** (inl 2.5×) |
| `out_music` | 5.267 | 4.652 **1.13×** (inl 1.00×) | 4.954 | 3.730 **1.33×** (inl 1.13×) | 0.150 | 0.150 1.00× |
| `dragon` | 0.360 | 0.326 **1.10×** (inl 1.05×) | 0.268 | 0.235 **1.14×** (inl 1.08×) | 1.094 | 1.099 1.00× |

The other 16 programs: medians within ±1% in the VM, 0.97–1.03× with
`-native`, and the same under Node. Their hot code is in functions too big
to inline, or in plain loops with no calls.

JS gains least: V8 inlines and removes copies itself. Two programs looked
slower under Node at first (`antiprime` 0.77×, `dragon` 0.91×, best of 7).
Over 11 runs the medians are the same: `antiprime` 1.790 / 1.791 / 1.788 s,
`dragon` 1.094 / 1.158 / 1.099 s.

Raw times: `report_copies_vm.json`, `report_copies_native.json`,
`report_copies_js.json`.
