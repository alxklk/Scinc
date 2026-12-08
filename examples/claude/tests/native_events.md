# native_events

Event callbacks when the program runs as compiled C (`Scinc -native`, since
2026-12-06).

Natives such as `Poll()`, `GetScincEvent()` and `Present()` let the window
system deliver events, and Scinc calls the function given to
`SetEventCallback` from inside them. With the VM, that callback runs in a
second VM loop; with `-native` it is a direct call of the callback's compiled
C function (`g.nativeCall` in `Scinc.cpp`'s `EventHandler`). `ws.h` sets a
callback too, so every program that includes it goes through this path.

The test opens a small window, counts the characters typed into it through
its callback, and stops at `.` or after 20 s:

    typed 'scinc', 5 characters
    callback called: yes
    frames drawn: yes

Run it by hand (type `scinc.` into the window):

    cd examples/claude/tests
    Scinc native_events.cpp
    Scinc -native native_events.cpp
    Scinc -native-gcc native_events.cpp

or without a person, in a virtual display, with `xvfb-run` and `xdotool`:

    ./native_events.sh                 # the VM
    ./native_events.sh -native         # compiled by libtcc
    ./native_events.sh -native-gcc     # compiled by gcc

All three print the lines above. The script waits for the program's window
(Scinc windows carry no process id, so it takes the newest visible window),
focuses it and types `scinc.`.
