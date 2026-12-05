# js_calls

Calls in the JS backend (`Scinc -js`). Each Scinc function is written as one
JS function, and a call is a plain JS call when it can be. This test takes
the calls down every other path and prints a checksum of each. The VM, Node,
the page and g++ print the same lines:

    depth 500: 1746
    depth 3000: 10500
    depth 5000: 17500
    even 2001: 0, odd 2001: 1
    long loop: 3289808
    many calls with loops: 2440
    pointers: 0 37861
    fib 25: 75025
    waits: 2030400

Run it:

    cd examples/claude/tests
    Scinc js_calls.cpp                 # the VM, the reference
    Scinc -js js_calls.cpp             # writes js_calls.cpp.js and .html
    node js_calls.cpp.js
    g++ -o js_calls js_calls.cpp && ./js_calls

What each line checks:
- **depth**: recursion of 500, 3000 and 5000 calls. JS calls nest only up to
  `SC_maxDepth` (1000, `ScincCRT0.js`); deeper calls go through the runtime
  loop.
- **even/odd**: mutual recursion.
- **long loop**: a callee that loops long enough to use up its jump budget
  (`SC_budget`), so it returns to the runtime in the middle of the call.
- **many calls with loops**: the same, a thousand times.
- **pointers**: calls through a function pointer, which always go through
  the runtime.
- **fib**: recursion within one function. Each call has its own JS locals,
  so a recursive call must not continue the caller's code.
- **waits**: `Wait` inside a callee. In the page, the program stops there
  and the page resumes it later. The JS calls on the way are dropped, so
  the callers' values must already be in Scinc memory.

g++ has no `Wait`: the program defines an empty one when `__SCINC__` isn't
defined.

The JS backend's design and timings are in
`../perf_suite/report_js_steps.md`.
