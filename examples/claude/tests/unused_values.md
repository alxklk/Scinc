# unused_values

The compiler doesn't copy out a value nobody reads. Postfix `++`/`--` and
compound assignments (`+=`, `-=`, ...) used as a statement, in the step of
`for`, or on the left of a comma used to copy their value into a temporary
anyway: the old value for postfix, the new one for compound assignments.
Now those copies are left out. For example, `micro_int`'s loop
`for(...;i++) s+=i^(i>>3);` went from 9 to 7 VM instructions a pass.

This test prints values from forms whose value is unused next to forms
whose value is used, which must still give the old value (postfix) or the
new one (compound assignment):

    int statements: 349
    float statements: 8.5000
    used: 30 10 11 15 31
    used float: 9.00 2.00 9.00
    used inside: 100 22 3 3 4 -1 3 5
    pointers: 7 5 7
    struct: 30 84.9976
    for and commas: 70 4 8 94
    loop: 725837488

Run it:

    cd examples/claude/tests
    Scinc unused_values.cpp            # the VM
    Scinc -asm unused_values.cpp       # the code, in unused_values.cpp.asm
    Scinc -js unused_values.cpp && node unused_values.cpp.js
    g++ -o unused_values unused_values.cpp && ./unused_values

All five print the lines above, and the build before the change printed the
same.

What each line checks:
- **int statements**, **float statements**: every compound operator, and
  `++`/`--`, as statements.
- **used**, **used float**: `c=b++` keeps the old value, `e=(b+=5)` the new
  one, also inside a larger expression.
- **used inside**: postfix and compound assignment inside an index
  (`arr[i++]=100`), an argument (`twice(i++)`), a `while` condition
  (`while(n--)`) and an `if` condition (`(k+=4)>3`). There the value is used.
- **pointers**: `p++;` as a statement, `*p++=7`, `int* q=p++`.
- **struct**: members through `.` and `->`.
- **for and commas**: `for(x=0, y=10; x<y; x++, y--)`, and `u++, u-=7;`.
- **loop**: the kind of loop this is for.

Left out: chained compound assignments (`w+=u-=7`), which Scinc groups from
the left with and without this change (`INTERPRETER_RECOMMENDATIONS.md`
§2.10 in the interpreter's source). Commas with a value, or of three or more
parts, were wrong too and are fixed; they have their own test, `comma.cpp`.
Pointer `+=` and `+` aren't supported, so the pointer line uses `p++` only.

The timings are in `../perf_suite/report_unused_values.md`.
