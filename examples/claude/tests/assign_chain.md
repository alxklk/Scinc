# assign_chain

Assignments group from the right, and an assignment can stand inside `?:`.
In C++ all assignments (`=`, `+=`, `<<=`, ...) and `?:` share one level and
group from the right.

Before the fix (2026-12-06), Scinc printed wrong values here with no message:
- The compound assignments had a higher priority than `=` and `?:`, and all
  but `<<=` and `>>=` grouped from the left:
  - `w+=u-=7` was `(w+=u)-=7`;
  - `b+=a=5` was `(b+=a)=5`;
  - `y+=x ? 10 : 20` was `(y+=x) ? 10 : 20`.
- An assignment in the middle of `?:` was split as if the `?:` were inside
  it: `x ? y=4 : y` was `x ? (y = (4 : y))`. That was so for `=` too.

The VM, Node and g++ print:

    1: 2 2
    2: 5 5 3
    3: 5 7
    4: 16 4
    5: 5 5 3
    6: 4 3 2
    7: 1 3
    8: 4.50 3.00
    9: 15 7 3.00
    10: 4
    11: 4
    12: 0 2
    13: 3 3
    14: 2 5
    15: 2 3
    16: 3
    17: 4
    18: 13
    19: 31
    20: 1 50

Run it:

    cd examples/claude/tests
    Scinc assign_chain.cpp
    Scinc -js assign_chain.cpp && node assign_chain.cpp.js
    g++ -o assign_chain assign_chain.cpp && ./assign_chain

What the lines check:
- **1–8**: chains of `=` and compound assignments, int and float.
- **9**: a compound assignment with a whole `?:` on its right.
- **10–15**: assignments and commas in the middle of `?:` and after its
  `:`.
- **16–20**: nested `?:`, `?:` inside `[]` and a call, and a comma after
  `?:`, which ends it.

Line 18 avoids `?:` with an array element in both branches
(`x ? arr[i] : arr[j]`). With `-noopt` that crashed the VM in some programs,
before and after this fix (`INTERPRETER_RECOMMENDATIONS.md` §2.11 in the
interpreter's source). `-noopt` was removed on 2026-12-07; with
optimization it works.

The fix: in the interpreter's `CPPLex.h`, all compound assignments have
level 160, right-to-left, like `=`. `SplitExpression` in `Process.h` no
longer splits between a `?` and its `:`.
