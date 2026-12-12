# Scinc interpreter internals and bytecode

### _For curious and adventurous_

The compiler turns a program into bytecode for a small virtual machine. The VM
runs it directly. The other back ends translate the same bytecode:

- `-native` and `-native-gcc` translate it to C;
- `-jit` translates it to x86-64 code;
- `-js` translates it to JavaScript.

`Scinc -asm file.cpp` writes the bytecode of a program to `file.cpp.asm`, in
the notation used below.

## VM architecture

The VM is a three-address, memory-to-memory machine. There are no data
registers: every operand is a place in memory or a constant, and the result is
written straight to memory.

Code and data are kept apart (Harvard architecture). Code is an array of
instructions, and code addresses are indexes in it. Data is one array of bytes.

### Instructions

Every instruction takes 16 bytes:

Field                     | Size     | Meaning
--------------------------|----------|-----------------------------------------
`cmd`                     | 1 byte   | the opcode
`dsts`, `sr0s`, `sr1s`    | 1 byte each | the segment of each operand
`dsto`                    | 4 bytes  | the offset of `dst`, or a constant
`sr0o`, `sr1o`            | 4 bytes each | the offsets of `src0` and `src1`, or constants

`FLDC` stores its 8-byte `double` constant in place of `sr0o` and `sr1o`
together.

### Operands and segments

An operand's address is the base held for its segment plus its offset:
`segs[seg]+offset`.

Segment | Listing   | Base                         | Used for
--------|-----------|------------------------------|-----------------------------------------------
SP      | `rsp[n]`  | the stack pointer            | arguments, the return value, locals and temporaries (offsets are negative)
THIS    | `this[n]` | the `this` register          | data members, from a method
GLOBAL  | `glob[n]` | 0                            | strings, globals, numeric constants
SA0–SA2 | `sa0[n]`  | a scratch address register   | whatever a pointer points to

An operand that is a constant (a jump offset, a size, an immediate value) is
written as a plain number.

There is no indirect addressing mode. To use what a pointer points to, the code
first loads the pointer into a scratch address register with `SAR0`, `SAR1` or
`SAR2`, then addresses through it:

```
0029 SAR1 rsp[-32]                    ; SA1 = the pointer kept at rsp[-32]
0030 ADD rsp[-24], sa1[0], rsp[-28]   ; ... = *p + c
```

### Registers

Register | Meaning
---------|---------------------------------------------------
IP       | the instruction pointer
SP       | the stack pointer (the SP segment's base)
this     | `this` of the method running (the THIS segment's base)
SA0–SA2  | scratch address registers (bases of those segments)

The program can't reach any of these directly. A hidden stack keeps the return
addresses of `CALL`, and the old values of `this` saved by `IAM`.

### Memory

Data memory is one array of bytes:

- **Strings:** they start at address 8.
- **Globals:** after the strings. They start zero-filled.
- **Numeric constants:** after the globals. The instructions with a constant
  operand can't hold every number, so others are stored here.
- **The stack:** after the constants. It grows upwards.
- **`malloc`:** it adds its block at the end of the array. `free` does nothing.

Stack memory isn't cleared: a local variable holds bytes of 0x12 until it is
written.

`int` and pointers are 4 bytes, `float` and `double` are 8 bytes, and `char`
is 1 byte (signed). All arithmetic on `float` is done in `double`.

### Code layout and start-up

- Code addresses 0–3 hold `FIN`, and 4–7 hold `NRET`. These are the return
  points for calls that the host makes into the program.
- The functions follow.
- `$init$` comes last. It sets the globals that have initialisers, calls
  `main`, and ends with `FIN`.

### Calls and stack frames

Arguments and the return value are passed on the stack, below the callee's SP.

- The caller writes each argument into its own temporaries: the return value
  takes the top slot, `arg0` comes just under it, `arg1` under that, and so on.
- Then the caller does `CALL`, without moving SP.
- The callee moves SP up with `ADDSP` by the size of its locals and
  temporaries. It finds its arguments and return slot just below them.
- Before `RET`, the callee puts SP back with a negative `ADDSP`.

```
; int Twice(int v){ return v*2; }
0013 ADDSP 4                     ; room for one temporary
0014 MULC rsp[-4], rsp[-12], 2   ; v is at -12: under the return slot and the temporary
0015 MOV4 rsp[-8], rsp[-4]       ; the return value
0016 ADDSP -4
0017 RET
...
0026 MOV4 rsp[-8], rsp[-36]      ; in main: the argument, below the return slot
0027 CALL 13 ; int Twice
0028 MOV4 rsp[-16], rsp[-4]      ; the result
```

A method call is wrapped in `IAM`/`NOTME`:

- `IAM obj` saves `this` on the hidden stack, and sets it to the address of
  `obj`.
- The method reaches the object's members as `this[n]`.
- `NOTME` brings back the saved `this`.

```
0040 IAM rsp[-48]                ; this = &p
0041 CALL 8 ; int P::Sum
0042 MOV4 rsp[-24], rsp[-4]
0043 NOTME
```

Native functions (`printf`, `malloc`, the graphics API and so on) take their
arguments the same way, through `NCALL n`. Here `n` is the function's number in
the host's table.

### Running

The interpreter runs instructions one after another until one of these hands
control back to the host:

- `NCALL`, or an `ICALL` through a native function pointer: the host runs the
  native function and resumes;
- `INT`: a software interrupt;
- `NRET`: the end of a call the host made into the program, for example a
  callback;
- `FIN`: the program has finished.

Jumps (`JMP`, `JMPZ`, the compare-and-jump instructions) take an offset from
their own address. `CALL` takes an absolute code address.

## Instructions

Operands are written `dst`, `src0`, `src1`. In the tables:

- `[x]` is the value at an operand's address;
- `x` alone is a constant held in the instruction;
- `ip` is the instruction's own address.

Integer operations work on 4-byte `int`, float operations on 8-byte `double`.

### Control

Bytecode | Operands               | Action                                                        | C++
---------|------------------------|---------------------------------------------------------------|---------------------
NOP      |                        | nothing                                                       | `;`
JMP      | off                    | `ip+=off`                                                     | `goto`, loops
JMPZ     | off, src               | if `[src]==0`: `ip+=off`                                      | `if(a)`, skipping the body
JMPNZ    | off, src               | if `[src]!=0`: `ip+=off`                                      | `a\|\|b`
JLS JGR JLE JGE JEQ JNE | off, src0, src1 | if `[src0] op [src1]` (`<` `>` `<=` `>=` `==` `!=`): `ip+=off` | `if(i<j)`
JLSC JGRC JLEC JGEC JEQC JNEC | off, src0, k | if `[src0] op k`: `ip+=off`                    | `for(…;i<10;…)`
FJNLS FJNGR FJNLE FJNGE FJNEQ FJNNE | off, src0, src1 | float compare: if **not** `[src0] op [src1]`: `ip+=off` (so a NaN jumps) | `if(x>y)`
SWITCH   | n, src, def            | look up `[src]` in the `n` `CASE` items that follow, and jump by the matching one's offset; if none matches, `ip+=def` | `switch`
CASE     | off, value, value      | one case of the `SWITCH` before it: for `value`, `ip=switch+off+1`. Never runs itself | `case 1:`
CALL     | addr                   | push `ip+1`, jump to `addr`                                   | `f();`
ICALL    | src                    | call the function whose address is `[src]`; a negative address is a native function | `pf();`
NCALL    | n                      | call native function `n`                                      | `printf(…);`
RET      |                        | pop the return address and jump there                         | `return`
NRET     |                        | as `RET`, then hand control back to the host                  | end of a callback
IAM      | obj                    | push `this`, then `this=&obj`                                 | `obj.Method();`
NOTME    |                        | pop `this`                                                    | after a method call
THAT     | dst                    | `[dst]=this`                                                  | `return *this;`, `&*this`
ADDSP    | n                      | `SP+=n`                                                       | entering or leaving a function
INT      | n                      | software interrupt: hand control to the host                  | `__builtin_interrupt(n);`
FIN      | n                      | stop the program                                              | end of `$init$`

### Addresses

Bytecode | Operands         | Action                                      | C++
---------|------------------|---------------------------------------------|---------------------
SAR0 SAR1 SAR2 | src        | `SAn=[src]`: load a pointer into a scratch address register | `*p`, `p->x`
SARX0 SARX1 SARX2 | X, i, size | `SAn=&X+[i]*size`: an array element's address into a scratch address register | `a[i]`, `p->a[i]`
SARP0 SARP1 SARP2 | p, i, size | `SAn=[p]+[i]*size`: the same through a pointer | `p[i]`
LDX1 LDX4 LDX8 | d, X, i | `[d]=[&X+[i]*w]`, w = 1, 4 or 8: an element copied out in one instruction | `x=a[i]`
STX1 STX4 STX8 | X, i, s | `[&X+[i]*w]=[s]`: an element copied in | `a[i]=x`
LDP1 LDP4 LDP8 | d, p, i | `[d]=[[p]+[i]*w]`: the same through a pointer | `x=p[i]`
STP1 STP4 STP8 | p, i, s | `[[p]+[i]*w]=[s]` | `p[i]=x`
LEA      | dst, src         | `[dst]=&src` (the address itself)           | `&a`
IDX      | dst, src, size   | `[dst]+=[src]*size`                         | `&a[i]`
OFFS     | dst, src, k      | `[dst]=[src]+k`                             | `&p->x`

### Moving data

Bytecode | Operands         | Action                                   | C++
---------|------------------|------------------------------------------|---------------------
MOV1     | dst, src         | copy 1 byte                              | `c=d;`
MOV4     | dst, src         | copy 4 bytes                             | `i=j;`
MOV8     | dst, src         | copy 8 bytes                             | `x=y;`
MOV      | dst, src, n      | copy `n` bytes                           | `s=t;` (a struct)
FILL     | dst, n, v        | set `n` bytes at `dst` to `v`            | zeroing an array
CLDC     | dst, k           | `[dst]=(char)k`                          | `c='a';`
ILDC     | dst, k           | `[dst]=k`                                | `i=5;`
FLDC     | dst, x           | `[dst]=x` (an 8-byte constant)           | `x=0.5;`

### Conversions

Bytecode | Action                          | C++
---------|---------------------------------|--------------------
I2F      | `int` to `double`               | `x=i;`
F2I      | `double` to `int`, cut toward 0 | `i=(int)x;`
I2C      | `int` to `char`                 | `c=i;`
C2I      | `char` to `int`, with its sign  | `i=c;`
UC2I     | `unsigned char` to `int`        | `i=u;`

Each has two operands: `dst` and `src`.

### Integer arithmetic and logic

Each of these has three operands, `[dst]=[src0] op [src1]`. `NEG`, `NOT` and
`LNOT` have two: `[dst]=op [src]`. `INC` and `DEC` have one.

Bytecode | Operation | Bytecode | Operation | Bytecode | Operation
---------|-----------|----------|-----------|----------|----------
ADD      | `+`       | AND      | `&`       | LS       | `<`
SUB      | `-`       | OR       | `\|`      | GR       | `>`
MUL      | `*`       | XOR      | `^`       | LE       | `<=`
DIV      | `/`       | SHL      | `<<`      | GE       | `>=`
MOD      | `%`       | SHR      | `>>`      | EQ       | `==`
NEG      | `-a`      | NOT      | `~a`      | NE       | `!=`
INC      | `a++`     | LNOT     | `!a`      | LAND     | `&&`
DEC      | `a--`     |          |           | LOR      | `\|\|`

The comparisons, `LAND` and `LOR` give 0 or 1. The compiler turns `&&` and
`||` into jumps, so the right side is only evaluated when it is needed.
`LAND x, x` is how it turns a value into 0 or 1.

The constant forms take the second operand from the instruction itself:
`[dst]=[src0] op k`.

Bytecode | Operation
---------|----------
ADDC     | `+ k`
SUBC     | `- k`
MULC     | `* k`
DIVC     | `/ k`
MODC     | `% k`
ANDC     | `& k`
SHRC     | `>> k`

### Float arithmetic

Bytecode | Operation
---------|----------------------------------
FADD     | `[dst]=[src0]+[src1]`
FSUB     | `[dst]=[src0]-[src1]`
FMUL     | `[dst]=[src0]*[src1]`
FDIV     | `[dst]=[src0]/[src1]`
FMOD     | `[dst]=fmod([src0],[src1])`
FNEG     | `[dst]=-[src]`
FMULC    | `[dst]=[src0]*k`, `k` a 4-byte `float` held in the instruction
FDIVC    | `[dst]=[src0]/k`, as `FMULC`
FLS FGR FLE FGE FEQ FNE | `[dst]=([src0] op [src1])`, an `int` 0 or 1

## An example

```cpp
#include <stdio.h>
struct P { int x; int y; int Sum(){ return x+y; } };
int a[10];
int Twice(int v){ return v*2; }
int main()
{
	P p; p.x=3; p.y=4;
	int s=0;
	for(int i=0;i<10;i++) { a[i]=Twice(i); s+=a[i]; }
	float f=s*0.5;
	if(f>10.)s=p.Sum();
	printf("%d\n",s);
	return 0;
}
```

`Scinc -asm` writes this listing, with the comments added here:

```
; int P::Sum
0008 ADDSP 4
0009 ADD rsp[-4], this[0], this[4]     ; x+y
0010 MOV4 rsp[-8], rsp[-4]             ; the return value
0011 ADDSP -4
0012 RET
; int Twice
0013 ADDSP 4
0014 MULC rsp[-4], rsp[-12], 2
0015 MOV4 rsp[-8], rsp[-4]
0016 ADDSP -4
0017 RET
; int main
0018 ADDSP 48                          ; p at -48, s at -40, i at -36, f at -32, temporaries
0019 ILDC rsp[-48], 3                  ; p.x=3
0020 ILDC rsp[-44], 4                  ; p.y=4
0021 ILDC rsp[-40], 0                  ; s=0
0022 ILDC rsp[-36], 0                  ; i=0
0023 JGEC 14, rsp[-36], 10             ; i>=10: leave the loop, to 0037
0024 LEA rsp[-24], glob[708]           ; &a[0]
0025 IDX rsp[-24], rsp[-36], 4         ; &a[i]
0026 MOV4 rsp[-8], rsp[-36]            ; the argument of Twice
0027 CALL 13 ; int Twice
0028 MOV4 rsp[-16], rsp[-4]
0029 SAR0 rsp[-24]
0030 MOV4 sa0[0], rsp[-16]             ; a[i]=Twice(i)
0031 LEA rsp[-24], glob[708]
0032 IDX rsp[-24], rsp[-36], 4
0033 SAR2 rsp[-24]
0034 ADD rsp[-40], rsp[-40], sa2[0]    ; s+=a[i]
0035 INC rsp[-36]                      ; i++
0036 JMP -13                           ; back to 0023
0037 I2F rsp[-24], rsp[-40]
0038 FMULC rsp[-32], rsp[-24], 0.5     ; f=s*0.5
0039 FJNGR 6, rsp[-32], glob[40]       ; not f>10.: skip to 0045 (10. is a stored constant)
0040 IAM rsp[-48]
0041 CALL 8 ; int P::Sum
0042 MOV4 rsp[-24], rsp[-4]
0043 NOTME
0044 MOV4 rsp[-40], rsp[-24]           ; s=p.Sum()
0045 MOV4 rsp[-12], rsp[-40]           ; printf's second argument
0046 ILDC rsp[-8], 8                   ; its first: the string at address 8
0047 NCALL 6 ; int printf
0048 ILDC rsp[-52], 0                  ; return 0, into main's return slot
0049 ADDSP -48
0050 RET
; auto $init$
0051 ADDSP 4
0052 CALL 18 ; int main
0053 MOV4 rsp[-8], rsp[-4]
0054 ADDSP -4
0055 FIN 0
```

A `switch` becomes a `SWITCH` followed by its `CASE` items, sorted by value.
Values without gaps are found by index, the others by binary search:

```
0012 SWITCH 3, rsp[-44], 10            ; 3 cases on k; default at 0022
0013 CASE 3, 1, 1                      ; k==1: 0012+3+1 = 0016
0014 CASE 5, 2, 2                      ; k==2: 0018
0015 CASE 7, 7, 7                      ; k==7: 0020
```

There is no assembler for this notation. It is for reading: to see what a line
of a program turned into, and why one way of writing something runs faster
than another.
