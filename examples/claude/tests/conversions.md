# conversions

Implicit conversions between `int`, `char`, `float` and function pointers
(TODOFIX #24), and a silent bug found on the way.

Until 2026-12-08 each of these stopped with an error:

| code | error |
|---|---|
| `f+=i`, `i+=f` (and `-=`, `*=`, `/=`) | "Unknown or unsupported operator +=" |
| `int G(char* s,int i){ return s[i]; }` | "Type conversion is not supported, char& to int" |
| `char Next(int x){ return 65+x; }` | "Type conversion is not supported, int to char" |
| `Echo('d')`, `Echo(65)` for a `char` parameter | "Strange argument type '$ERROR_TYPE$' and 'char'" |
| `Echo(x)` with an `int` (or `float`) `x` | "Argument type does not match, 'int' and 'char'" |
| `Half(c)` with a `char` `c` for a `float` parameter | "Argument type does not match, 'char' and 'float'" |
| `IsNull(0)` for a `char*` parameter | "Function arguments don't match any overload" |
| `float f=c;`, `char c=f;` | "Unimplemented or impossible type conversion" |
| `Fn f=Sq;`, `Apply(Sq, 3)` | "Unimplemented or impossible type conversion" |

**The silent bug.** A compound assignment to a `char`, `c+=1`, compiled and
left `c` unchanged: the `char` was widened into a temporary `int`, the
operation was done on that, and the result was never stored back
(TODOFIX #47).

What changed (`Process.h` unless noted):

- **Compound assignment.** A `char` left side is now written back from its
  `int` copy (`I2C`). In the mixed `int`/`float` branch, `f+=i` is done in
  place on the float; `i+=f` is done on a float copy of `i` and converted
  back, as in C (`k=1; k+=-0.5;` gives 0, not 1).
- **Return values** (`ProcessTypeConversion`): any pair of `int`, `char`
  and `float`, also through a reference (`return s[i]`); `char`<->`float`
  goes through an `int`. A constant returned from a `char` function is
  stored with `CLDC`.
- **Arguments** (`ASTECodeGenCall`): a constant for a `char` parameter,
  an `int` or `float` for a `char` parameter, a `char` for a `float`
  parameter, a character literal for an `int` or `float` parameter.
- **`0` for a pointer parameter.** Overload lookup (`FindWithArgs`,
  `Syntaxx.h`) lets a literal `0` match a pointer parameter, but only when
  no overload matches without that, so with `Pick(int)` and `Pick(char*)`,
  `Pick(0)` still calls `Pick(int)`.
- **Assignment** (`TokensCodeGenAssign`): `char`<->`float` through an `int`.
- **Function name to function pointer.** `EmitFuncNameAddr` emits the
  function's address, as `&Sq` already did, in an assignment, an
  initializer (also a global one) and an argument. `IsTypesConvertible`
  (`Type.h`) accepts a function for a pointer to its type.

The test prints:

    float op= int: 1.25
    int op= float: 5
    int += -0.5: 0
    value: 2.25 2.25
    char op=: 2 14 6 101
    return char& as int: 66
    return char as int: 120
    return int as char: C B
    return int/float: 3 3
    return float/char: C 97
    char params: d A D E
    float params: 34 2 50
    0 as pointer: 1 0
    overload: 1 2
    method: -1
    char/float assign: 130 C
    function pointers: 9 6 16 25 10

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc conversions.cpp
    g++ -o /tmp/cv conversions.cpp && /tmp/cv

Found on the way, not fixed (TODOFIX):

- **#44** a Scinc `char` is unsigned: `char c=-1;` reads as 255, and
  `char w=120; w+=10;` as 130, where g++ gives -1 and -126. The test avoids
  values above 127;
- **#45** a call through an array element, `t[0](6)`, gives "Syntax, extra
  items after ']'"; copying it to a variable first works;
- **#46** `++` and `--` on a `char`: "Unimplemented user-def
  increment/decrement postfix operator ++".
