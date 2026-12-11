# array_init

Arrays whose size comes from their initializer (TODOFIX #52), and string
initializers of `char` arrays.

`int a[]={1,2,3};` has 3 elements and `char t[]="ab";` has 3 (the string's
bytes and its 0). A trailing comma doesn't count. In a multidimensional
array only the first size can be left out: `int m[][2]={{1,2},{3,4},{5,6}}`.
`char br[]={"xyz"}` is the same as `char br[]="xyz"`.

Errors: `int a[];` gives "Array size missing: give a size or an
initializer", `int a[]={};` gives "Array of size 0", and a string longer
than its array, `char s[2]="ab"`, gives "String of 3 bytes (with its 0) is
too long for 'char[2]'" (C++ refuses it too; C would drop the 0).

Bugs fixed along the way, both older than #52:

- Two arrays initialized with the same string: the second one came out
  empty, `char a[5]="ab"; char b[5]="ab";` printed `ab` and nothing.
- String rows of a 2D array, `char w[3][6]={"red","green","blue"}`, were
  placed one after another instead of 6 bytes apart: `red een ue`.

The test covers global and local arrays of `int`, `double`, `char`,
`char*` and structs, escapes in a string, `{"xyz"}`, a list of `char`s,
a 2D `int` array, string rows of a 2D `char` array, initializer elements
that are expressions and function calls, and two arrays with the same
string, one of them changed afterwards.

g++, the VM, `-native`, `-native-gcc` and Node print the same.

    cd examples/claude/tests
    Scinc array_init.cpp
    g++ -o /tmp/ai array_init.cpp && /tmp/ai
