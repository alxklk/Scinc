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

Arrays with compile time known sizes (a literal or a macro; `const int` cannot be used as a size), structs, classes, pointers and references can be used to extend types. Struct can contain arrays or other structs, array can contain structs.

Non capturing lambdas are supported, however not in all contexts: it is possible to init or assign variable or class member with compatible pointer to function type, passing lambda as an argument to a function also possible.

Major type conversions between base types are supported, however, they can cause extra operations and sometimes buggy or missing. It is known issue and author works on fixes and improvements. For example, `float += int` fails (write `y += 36.0`), and a `char` array element read directly in a boolean context (`if (s[i])`) is always true (compare with `!= 0`).

Conditional operator `?:` with a function call in either branch silently ends the program, use `if` instead.

`struct`, `class` correspond to their C++ analogs. For now, there are some limitations:
* no bit fields
* no constructors and destructors
* members access (`public:`, `private:`, `protected:`) ignored, `const` is ignored too
* user defined overloaded operators don't support freestanding implementation yet
* `operator[]` and `operator->` cannot be overloaded for now

Function member can be declared as `static` and then called with namespace resolution operator `::`.

Variable declarations support only one variable at a time: `int a; int b;` is OK, `int a,b;` will cause an error.

Local variable declarations support initialization, arrays can be initialized with initialization lists: `int x[3]={1,2,3};`, missing items are implicitly 0. Be aware of the fact, that list is stored in constant segment and event empty list will occupy space, for example, `int x[4]={};` will be compiled into 4*sizeof(int) zero bytes.

Unlike C++, global variables without initializer are not zeroed: VM memory is filled with `0x12` at start (small programs may get zeros by chance). Clear them in code before use.

Pointer and references are supported, with some (reasonable, from author's sight) limitations:
 * their usage in type and variable declarations is limited to one at a time, i.e. `int * ptrx;` is OK, `int ** ptrptrx;` is not. Need pointer to pointer? Declare intermediate type.
 * no pointer arithmetic (`p + 1`), index a pointer instead (`p[1]`).
 * a cast `malloc` result cannot be assigned directly to an array element indexed by a variable (`a[i]=(int*)malloc(n);` fails), assign it to a local pointer first.
 * multiple star is not supported, including implicit reference. Only one at a time. Need more? Use temporary variable. This is because one star pointer dereference is supported at the byte code level and adding additional indirection would bring significant complications. However, this feature may be implemented later.


## Preprocessor

Preprocessor supports object-style and function-style (with ...) macros, `__SCINC__` macro is defined, can be useful if someone needs conditional compilation. Stringification and token glueing works sometimes slightly differently comparing to c++.

`#include <...>` is ignored, `#include "..."` works, but only in current folder. Some include directives can be handled separatedly, for example, `#include "graphics.h"` will not cause compiler to for this file in current folder, instead graphic window will be created and some bindings to native functions will be made.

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
