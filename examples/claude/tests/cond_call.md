# cond_call

Function calls inside `?:` branches and inside initializer lists.

Both are compiled into a separate code buffer first (`path1`/`path2` in
`ASTECodeGenConditionalOp`, `patchOut` in the initializer list code, both
in `Process.h`), which is then copied into the function's code. Until
2026-12-07 only the instructions were copied, not the buffer's call links,
so every `CALL` in it kept target 0 and the program ended silently with
exit status 0:

```cpp
int h=c ? Twice(3) : 0;          // printed nothing after this line
int v[3]={F(1), 2, F(3)};        // the same
```

Now `CCodeGen::Append` (`CodeGen.h`) copies the links too, moved to their
new addresses.

Global initializer lists with calls had a second problem: at global scope
every call was written straight into the startup code, ahead of the rest of
the list's code, and the startup code had no room for temporaries. So
`int ga[3]={Twice(1), 7, Inc(9)};` gave every element the last call's value
(`10 7 10` instead of `2 7 10`). A global call now goes where the rest of its
expression goes, and the startup code reserves a frame for its temporaries
and call arguments, as a function does.

The test covers one and both branches, `?:` as an argument, nested `?:`, in a
loop, `double` and struct results, recursion, function pointers, local and
global initializer lists and a struct initializer.

    cd examples/claude/tests
    Scinc cond_call.cpp
    g++ -o /tmp/cc cond_call.cpp && /tmp/cc

g++, the VM, `-native`, `-native-gcc` and Node print the same 13
lines.
