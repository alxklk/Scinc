# pp_if

`#if` and `#elif` with an expression (TODOFIX #68).

The expression is an integer one, computed as C does: `defined X` and
`defined(X)` are 1 or 0, macros are expanded (function-like ones too), and
a name left after that is 0. It has C's operators and precedence: `?:`,
`||`, `&&`, `|`, `^`, `&`, `==`, `!=`, `<`, `<=`, `>`, `>=`, `<<`, `>>`,
`+`, `-`, `*`, `/`, `%`, and unary `!`, `~`, `-`, `+`. Numbers may be
decimal, hex or octal, with `u`/`l` suffixes, and character constants
such as `'A'` work too.

Only the first true branch of an `#if`/`#elif` chain is taken; the `#elif`
expressions after it, and everything inside a skipped block, aren't
evaluated, so `#elif 1/0` there is no error.

Spaces between `#` and the directive's name are allowed: `#  if X`,
`#  define N 5`, `#  include <stdio.h>`. Before, such lines were ignored.

`#error text` stops the compilation with "#error text". Errors in an
expression ("Division by zero in #if expression", "Missing ')' in #if
expression", "Unpaired #elif", "#elif after #else", ...) are reported at
the directive's file and line and stop the compilation too. An `#if` left without `#endif` gives
"Unterminated #if: no #endif for it" at the `#if`. Preprocessor
warnings (`#warning`, a macro defined again) are printed with their file
and line.

With `-D`, a program can choose a branch from the command line:
`Scinc -DLEVEL=3 prog.cpp`.

The test covers `#if`/`#elif`/`#else` chains, `defined` in both forms,
an undefined name, function-like macros, all operators, literals with
suffixes, nested `#if` inside a taken and a skipped block, and
`#ifdef` mixed with `#if`.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc pp_if.cpp
    g++ -o /tmp/pi pp_if.cpp && /tmp/pi
