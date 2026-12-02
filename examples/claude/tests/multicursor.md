# multicursor

More cursors in the editor of `../tui/tvedit.h`, checked without a terminal.
The program makes editor windows as tvdemo and t2fc do, gives them keys,
clicks and commands the way tv.h would, and after each step compares the
text and the cursors with what they should be.

    cd examples/claude/tests
    Scinc multicursor.cpp               # the VM
    Scinc -js multicursor.cpp           # writes multicursor.cpp.html (and .js)
    node multicursor.cpp.js

It checks:
- adding cursors: Ctrl+Alt+Down, Ctrl+click (and a second Ctrl+click on one
  takes it away), Ctrl+D (the word, then each next occurrence until there
  are no more), Cursors on lines, and typing on a block of columns, which
  pads lines that end before the block with spaces;
- typing, Backspace, Delete, Enter (with its indentation), Tab and
  Shift+Tab at every cursor, and Shift with the arrows selecting at each;
- the cursor keys, End, Home and Down, each cursor keeping its own column;
- that the other cursors move with the text an edit changes, and that
  cursors that meet become one;
- a paste with as many lines as there are cursors (a line each) and one
  with another number (all of it at each);
- that one undo takes back an edit at all the cursors, the spaces a block
  added with it, and leaves one cursor;
- that Esc and a plain click leave one cursor;
- overwrite mode (Ins): typing replaces the characters at each cursor and
  adds at line ends, undoes as one step, and Ins again goes back to
  inserting.

The lines read `ok    what: result`, or `FAIL` with what was expected; the
last one counts them, and the exit code is the number that failed. The
VM, Node and the page give the same lines.

Copying is not checked here, since it also goes to the desktop's
clipboard. Neither is drawing: tvdemo draws all the cursors itself, blinking, as
underlines when inserting and blocks when overwriting, the other cursors'
selections, and "3 cursors" on the frame.
