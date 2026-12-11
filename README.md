# Scinc

![Scinc picture](scinc.png)

(pronounced as \[stsɪnk\])

_Skinks are lizards belonging to the family Scincidae and the infraorder Scincomorpha._
_(Wikipedia)_

Small and simple statically strong typed embeddable interpreted programming language.

Syntactical and semantical subset of C++. Can be embedded in another applications or run by interpreter. Scinc program is correct C++ program and thus can be compiled into native code without changes.

Current VM realization runs on own virtual processor and virtual address space. Speed is about 9-11 host CPU clock cycle per VM opcode. On modern 4.5 GHz desktop CPU it is ~500 million vm opcodes per second. It is enough for realtime audio synthesis, or even for simple realtime sound processing (record from microphone -> FFT -> frequency domain manipulation -> reverse FFT -> playback), there are some examples in examples/sound folder. Performance critical and low level functionality can be developed as external  module (.so or .dll) and dynamically linked at runtime. As an example, see microphone input functionality in external dynamic libs.

## Motivation

Scinc is intended to be used as a script embeddable language for high level application logic and for rapid functionality prototyping, with possibility to convert it into C++ with minimal effort.

Language itself is intended to be reasonably limited subset of C++, moving towards better compatibility with standard compilers. Constantly growing set of minimal feature tests is used to check it after all changes in lexer, parser, backend or VM. There are the reasons, why C++ was choosen:

* author knows C++ well enough
* there are a lot of editors/IDEs that support C++
* standard language with competing compilers allows easy and reliable tests: just compile test program with G++/Clang/MSVC and compare output stringwise
* no version compatibility questions: new versions of Scinc will be more and more compatible with C++ _(hopefully)_

## Language features and description

### So far, these base data types are supported:

Name|example|meaning
----|-------|----
`char`|`'a'`, `"12345"`|1 byte character. Single char literal implicitly converted to int, string literal "123456" is stored in constant segment, implicitly terminated with `'\0'` and converted to `char*` pointer to 0th element
`int`|`3`, `0xff`|signed integer, underlying type is default 32 bit signed int
`float`|`3.14`, `.5f`, `-1.5e+3`|IEEE float. Underlying native type is `double`, so, `sizeof(float)` equals `8` in Scinc

`double` is accepted and is the same as `float`. There are no `long`, `short` or `unsigned` types.

Arrays with compile time known sizes (a literal, a macro, or a `const int` set from a constant expression, `const int N=4; int a[N];`), also multidimensional (`int m[2][3]`), structs, classes, pointers and references can be used to extend types. Struct can contain arrays or other structs, array can contain structs.

`enum` works as in C: the enumerators are `int` constants (usable as array sizes and `case` labels) and the enum's name is another name for `int`, so it isn't a type of its own for overloading. Scoped enums (`enum class`) and enums declared inside a struct or class are not supported.

Non capturing lambdas are supported, however not in all contexts: it is possible to init or assign variable or class member with compatible pointer to function type, passing lambda as an argument to a function also possible.

Conversions between `int`, `char` and `float` are implicit, as in C: in assignments and compound assignments (`f += i`, `i += f`, `c += 1`), arguments (`F('d')` for a `char` parameter), return values (`return s[i];` from an `int` function) and conditions (`if (s[i])`, `!c`). A literal `0` can be passed for a pointer parameter, and a function name stands for its address (`Fn f = Sq;`). A `char` is signed, as in g++ on x86: `char c = 200;` reads as -56. Use `char` for text and `unsigned char` for bytes (0..255); `signed char` is the same as `char`. Other `unsigned` types are not supported yet. `++`, `--`, unary `-` and `~` work on a `char` too (the result of `-c` and `~c` is an `int`), and a `char` can be a `switch` key.

`struct`, `class` correspond to their C++ analogs. For now, there are some limitations:
* no bit fields
* members access (`public:`, `private:`, `protected:`) ignored, `const` is ignored too, except `const int N=...;` (also `const float`, `const double`) with a constant initializer: `N` is then a named constant, folded into expressions, usable (an int one) as an array size or a `case` label, and can't be assigned or have its address taken
* user defined overloaded operators don't support freestanding implementation yet
* `operator[]` and `operator->` cannot be overloaded for now

Function member can be declared as `static` and then called with namespace resolution operator `::`.

Constructors and destructors work as in C++, in the class or defined outside it (`P::P(int a) {...}`, `P::~P() {...}`). A constructor runs where an object is declared (`P p;`, `P p(1,2);`, `P p={1,2};`) and is chosen like an overloaded function; it can have a member initializer list (`P(int a): x(a), m(1,2) {...}`), applied in declaration order. A destructor runs at the end of the object's block and on `return`, `break` and `continue` that leave it, the last declared first. Globals are constructed before `main` and destroyed after it returns, and a parameter passed by value is destroyed when its function returns. Fields and array elements are constructed and destroyed too. `P(1,2)` in an expression is a temporary built by the constructor (`v = Vec(1,2);`, `return Vec(x,y);`). Differences from C++: a temporary is never destroyed, a local object returned by value is destroyed at `return` (no copy elision), a copy constructor runs only for `P b(a);`, not for `P c=a;` or a by-value argument, and `P p{1,2};` is not supported.

Functions and member functions can be overloaded, by the number of parameters and by their types (`F(int)`, `F(double)`, `F(char)`, `F(int*)`). A call goes to the overload its arguments fit with the least conversion: the same type before `char` to `int`, and that before any other conversion; on a tie the one declared first wins, where g++ reports an ambiguous call. A character literal `'a'` counts as a `char` here. `float` and `double` are one type, so they can't tell overloads apart.

Parameters can have default values, as in C++: `int F(int a, int b=2, const char* s="x")`. A default must be a constant: a number, a character, a string, `0` for a pointer, a named constant or enumerator, or an expression of these. A global variable as a default, valid in C++, is not supported.

An array's first size can come from its initializer, as in C: `int a[]={1,2,3};` has 3 elements, `char t[]="ab";` has 3 (with the string's 0), `int m[][2]={{1,2},{3,4}};` is a 2×2 array. A string longer than its `char` array, counting its 0, is an error, as in C++.

A declaration can name several variables or fields: `int a=1, b, *p=&a, m[3];`. As in C, `*`, `&` and array sizes belong to each name, so in `int* p, n;` only `p` is a pointer. Initializers run left to right and can use the names before them: `int u=10, v=u*2;`.

Local variable declarations support initialization, arrays can be initialized with initialization lists: `int x[3]={1,2,3};`, missing items are implicitly 0. Be aware of the fact, that list is stored in constant segment and event empty list will occupy space, for example, `int x[4]={};` will be compiled into 4*sizeof(int) zero bytes.

Global variables without initializer are zeroed, as in C++. Local variables are not: the stack is filled with `0x12` at start, so an uninitialised local `int` reads as `0x12121212`.

Pointer and references are supported, with some (reasonable, from author's sight) limitations:
 * any number of `*` and one `&` can be used in declarations, parameters, `typedef` and `sizeof`: `int** pp;`, `int main(int argc, char** argv)`, `void Set(int*& r)`, `typedef int Row[3];`. Declarators in parentheses are not supported: for a pointer to an array use a typedef (`Row* p;`); function pointers have their own syntax (see lambdas).
 * pointer arithmetic as in C: `p + n`, `n + p`, `p - n`, `p += n`, `p -= n` move by `n` elements, `p - q` counts the elements between two pointers to the same type, and pointers compare with `==`, `!=`, `<`, `>`, `<=`, `>=`. An array stands for the address of its first element (`int* e = arr + 10;`).
 * a cast `malloc` result cannot be assigned directly to an array element indexed by a variable (`a[i]=(int*)malloc(n);` fails), assign it to a local pointer first.


## Preprocessor

Preprocessor supports object-style and function-style (with ...) macros, `__SCINC__` macro is defined, can be useful if someone needs conditional compilation. Stringification and token glueing works sometimes slightly differently comparing to c++.

Conditional compilation works as in C: `#ifdef`, `#ifndef`, `#if` and `#elif` with an integer expression (`defined X`, macros, C operators; a name that isn't a macro is 0), `#else`, `#endif`. `#error text` stops the compilation, `#warning text` prints a warning. `-Dname=value` on the command line defines a macro, so `Scinc -DLEVEL=3 prog.cpp` can choose an `#if` branch.

`#include "name"` is looked for as in C: in the folder of the file holding the `#include`, then in the folder of the main program, then in the folders given with `-I dir` on the command line, then in the current folder; a file not found is an error. `#include <name>` is looked for only in the `-I` folders and is ignored if it isn't there (standard headers such as `<stdio.h>` are built in; `"stdio.h"` in quotes is the same). Some include directives are handled separately, for example, `#include "graphics.h"` does not read a file: a graphic window will be created and some bindings to native functions will be made.

## Error messages

Error messages are sometimes confusing or missing, sometimes extra.

![Error picture](error.png)

## Dynamic linking

It is relatively easy to link function from shared library (.dll on Windows, .so on Unix-like), see examples/dynamic_native

## Javascript Backend (experimental)

There is experimental JS backend. VM bytecode is transformed into simplified Javascript and saved into `code.js` file. Web Runtime library ([webRT](webRT) folder content) should be in same folder. Code can be executed in browser by opening [index.html](webRT/index.html).

## Runtime library

Interpreter has some bindings to native functions, some kind of runtime library. This is not a part of the language and provided as an example. Can (and probably will) be changed in future. Many standard functions are missing, for example `floor()`, `fabs()`, `rand()`, `usleep()`. `malloc()` grows VM memory and `free()` does nothing, so allocate once and reuse.

Following code can be automatically generated, for latter using on IDE for code completion. Run Scinc -hdr <source.cpp>

```c++
// Predefined macros

#define Present() __builtin_interrupt ( 10 )
#define __SCINC__
#define bool int
#define exit(x) __builtin_finish ( x )
#define false 0
#define true 1

// Graphics with SVG 'path d="..."'-like semantics
// available if "graphics.h" is included
class Graph
{
	// Move to x,y
	void M(float,float);
	// Relative move to x,y
	void m(float,float);
	// Line to x,y
	void L(float,float);
	// Relative line to x,y
	void l(float,float);
	void pl(float,float);
	void pm(float,float);
	// Close shape
	void close();
	// Clear shape
	void clear();
	// Cubic Bezier curve
	void C(float,float,float,float,float,float);
	// Relative cubic Bezier curve
	void c(float,float,float,float,float,float);
	// Quadratic Bezier curve
	void Q(float,float,float,float);
	// Relative quadratic Bezier curve
	void q(float,float,float,float);
	// fill with nonzero rule
	void fill1();
	// fill with even-odd rule
	void fill2();
	// stroke contour
	void stroke();
	// finalize shape before filling or stroking
	void fin();
	// set color
	void rgba(float,float,float,float);
	void rgb(float,float,float);
	void gray(float);
	void alpha(float);
	// set stroke width
	void width(float,float);
	void graddef(float);
	void gradend();
	void gradstop(float,float,float,float,float);
	void gradient(float);
	void graduse(float);
	void g_0(float,float);
	void g_x(float,float);
	void g_y(float,float);
	void t_0(float,float);
	void t_x(float,float);
	void t_y(float,float);
	// 
	void next();
};

inline int glyph(int);
inline int gtext(char*);
inline int GC(char*);
inline void PutPixel(int,int,int);
inline int GetPixel(int,int);

// 
inline void Interrupt();
inline float Time();
// IO
inline int printf(char*,...);
inline int snprintf(char*,int,char*,...);
inline int puts(char*);
inline int stext(char*,int,int,int);
// math
inline float sin(float);
inline float cos(float);
inline float sqrt(float);
// User interaction
inline void GetMouseState(int&,int&,int&);
inline int SetMouseCapture(int);    // 1: hide the pointer, keep it in the window; returns 1 if captured
inline int GetMouseMotion(int&,int&); // the movement since the last call, in screen pixels; returns 1 while captured
inline int GetKeyEvent(int&,int&);
inline int KeyPressed(int);
// sound
inline int snd_add(int);
inline void snd_data(int,int,float,float);
inline void snd_out(float,float);
inline void snd_play(int);
```
For information about VM and interpreter internals, see [Bytecode.md](Bytecode.md)
