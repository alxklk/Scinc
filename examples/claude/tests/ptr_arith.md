# ptr_arith

Pointer comparison, subtraction and pointer + int (TODOFIX #22).

Until 2026-12-09 Scinc refused all of these ("Wrong or unsupported binary
operator or its arguments int*-int*"); only `p==0`, `p++` and `p[i]`
worked. Now, as in C:
- `p==q`, `p!=q`, `p<q`, `p>q`, `p<=q`, `p>=q` compare the addresses;
- `p-q` is the number of elements between two pointers to the same type;
- `p+n`, `n+p`, `p-n`, `p+=n`, `p-=n` move by `n` elements; `n` can be an
  `int` or a `char`;
- an array stands for the address of its first element: `arr+10`,
  `q==arr+3`, `&arr[7]-arr`.

`ASTECodeGenPointerOp` in `Process.h` does it: `p+n` is `OFFS` with a
constant, or `MOV` + `IDX` (n times the element size), `p-q` is `SUB` and
`DIV` by the element size, an array operand gets `LEA` first.

Refused with a message: `p+q`, `n-p`, pointers to different types
(`void*` compares with any pointer), and `+=` on an array or a temporary.

The test covers `int`, `char`, `double` and struct elements, a struct with
an array and a pointer into it, rows of a 2D array, an array of pointers,
an `int*&` parameter, `void*`, and loops over `from<to`, `e-s` string
length and a search returning a pointer.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc ptr_arith.cpp
    g++ -o /tmp/pa ptr_arith.cpp && /tmp/pa
