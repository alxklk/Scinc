# Claude examples

Example programs written in Scinc and verified to run with the `Scinc`
interpreter (`Scinc <file.cpp>` from the file's own directory). Organised into
three sections.

## simple/ — plain console programs (`stdio.h` only)

| File | What it does |
|------|--------------|
| `hello.cpp` | "Hello, World!" |
| `99bottles.cpp` | The "99 Bottles of Beer" song (299 lines) |
| `fizzbuzz.cpp` | FizzBuzz for 1..100 |
| `fibonacci.cpp` | First 20 Fibonacci numbers (iterative) |
| `factorial.cpp` | Recursive factorial, 1!..12! |
| `primes.cpp` | Sieve of Eratosthenes, primes below 100 |

## sound/ — audio (intrinsic `sound.h`)

| File | What it does |
|------|--------------|
| `whitenoise.cpp` | White-noise generator via the `CSound` API; plays ~3 s |
| `fractal_melody.cpp` | 4-track generative synth: a Thue-Morse fractal drives lead (2-op FM), harmony and bass at three time scales, over a drum track; A-minor-pentatonic, ping-pong delay; sound-only, runs until Ctrl-C |
| `fractal_melody_scope.cpp` | The same synth with a window: oscilloscope, 16-step beat grid, a "fractal roll" plotting the lead/bass walk, and per-track VU meters. Tempo & scale are set on the CLI (`Scinc fractal_melody_scope.cpp [bpm] [scale]`) or live (keys `1`-`5` scale, `-`/`+` tempo) |
| `track_editor.cpp` | A 4-track visual melody editor (in the spirit of `examples/sound/melody_matrix.cpp`, but each grid is an independent instrument track). Paint 16-step patterns with the mouse; click a track header to cycle its instrument through 8 synthesized voices — EPiano/Bell (2-op FM), Pluck (Karplus-Strong), Square, Pad (detuned saws), Organ (additive), SubBass, and Drums (row picks kick/snare/hat/clap). `T` random, `C` clear, `-`/`+` tempo |
| `sound_envelope.cpp` | Port of Lowland/SoundEnvelope: an instrument is a stack of oscillators, each with a hand-drawn single-cycle waveform (keyframes joined by none/linear/S-curve/spline/sine, or per-cycle noise), a delay-ADSR envelope, a frequency multiplier/offset and a volume. Play it from the computer keyboard (`Q 2 W 3 E` … two octaves); drag waveform points, right-click adds/removes them; `PgUp`/`PgDn` pick an oscillator, `Ins` adds one, `M`/`S` mute/solo; `F5` records, `F7` replays, `F2` saves to `<file>.new`. Loads and saves JSON (`Scinc sound_envelope.cpp [instr.json]`) |

## graphic/ — animation (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `lissajous.cpp` | Animated 3:2 Lissajous curve; runs until the window is closed |
| `raytrace.cpp` | Ray-traced metal still life: silver sphere, bronze cube (balanced on one vertex, space diagonal vertical) and gold torus on a checkerboard plane (reflectance 0.3), off-axis camera; resolution from the command line (`Scinc raytrace.cpp [w h]`, default 640×480); renders one frame with 2×2 AA, shows it, and saves `raytrace.png` |

## JVG_Test_Suite/ — SVG in the browser page (`Scinc -js`)

Four tests, each in its own folder with its SVGs, to compare the VM with the
page (`Scinc -js`), where SVGs are embedded as JVG; see its `README.md`.

| Folder | What it shows |
|--------|---------------|
| `drawings/` | Each SVG of `graphic/SVG`, still and animated at a fixed time |
| `anim_sheet/` | `svganim`'s feature sheet (no PNG saved) |
| `star_sheet/` | Triplity's sprite sheet (no PNG saved) |
| `bear_board/` | `games/bear_bees` with the board already filled |

## tests/ — test programs, each with a readme of the same name

Tests to compare the VM with the browser page (`Scinc -js`); `<test>.md`
says what each shows.

| File | What it shows |
|------|---------------|
| `soft_stroke.cpp` | Soft strokes `width(w, h)` in a table of w by h, with how many canvas strokes the page uses for each |
| `soft_fill.cpp` | Soft-edged fills, `width(w, h)` then `fill2`, in the same table, beside `fill1` (which ignores `width`) |
| `circles.cpp` | `Circle(x, y, r, w, a, col)`, the soft ring, in a table of r by (w, a), translucent overlaps and ophiura-like dots |
| `graph_methods.cpp` | Every `Graph` method, drawn without a window into PNGs, with path measurements printed and an MPEG written: compares two builds (VM, native) byte for byte |
| `dynlink_js.cpp` | `[[scinc::dynlink]]` functions in the JS backend, from `dynlink_js.js`: every argument and result kind, structs, a library's own state and `init()`, a call that suspends the page (JS only) |
| `files_js.cpp` | stdio files (`fopen`, `fgets`, `fread`, `fwrite`, `fprintf`, `fseek`, ...) with the VM, under Node and in a page, where read-only files are embedded and written ones are kept in the browser between visits |
| `scgl_js.cpp` | The OpenGL functions of `opengl/scgl.h` as numbers: flat shading, lights, fog, textures, display lists, wide lines, vertex arrays and a GLSL 1.20 shader, each drawn into a float framebuffer and read back; the VM (`scgl_dl.so`) and the page (`scgl_dl.js`, WebGL 2) print the same lines |
| `term_dl_js.cpp` | The functions of `tui/term.h` that need no terminal (clock, saving, loading and listing files, environment) with the VM (`term_dl.so`), under Node and in a page (`term_dl.js`), where files are kept in the browser as `fopen`'s are |
| `switch_bench.cpp` | What a `switch` of 256 cases costs by the position of the case taken, against the bare loop, with the VM and under Node |
| `argv_js.cpp` | `main`'s `argc` and `argv` with the VM, under Node (`node argv_js.cpp.js a b`) and in a page (`argv_js.cpp.html?a&b`) |
| `multicursor.cpp` | More cursors in `tui/tvedit.h` without a terminal: adding them (Ctrl+Alt+Down, Ctrl+click, Ctrl+D, Cursors on lines, typing on a block), typing, Backspace, Delete, Enter, Tab, Shift+Tab, cursor keys and paste at each, joining cursors that meet, one undo for an edit at all of them, and overwrite mode (Ins); the VM, Node and the page print the same |
| `term_emu_js.cpp` | The terminal emulator of `tui/term_dl.js` against a real terminal: escape sequences move the cursor (moves, tabs, wrapping, scrolling regions, UTF-8, SGR) and the terminal is asked where it is (CSI 6n) and what it is (DA1); the VM in xterm and the page print the same lines |
| `checkers_rules.cpp` | The rules of `checkers/checkers.h`: perft counts from the start (English compared with the published ones, Eastern European printed) and positions for what differs between the two rule sets (a man crowned mid-capture, men capturing backwards, flying kings and where they must land, a captured piece blocking until the move ends), and giveaway (the computer giving its last man away; a blocked side scored as winning); the VM and Node print the same |
| `chess_rules.cpp` | The rules of `chess/chess.h`: perft counts for the start and four tricky positions, all equal to the published ones; move names (disambiguation by file, rank or both, en passant, promotions, `+` and `#`); castling (not through or out of check, rights lost when the rook moves); checkmate, stalemate, too little material, repetition; the computer finding mates and mating with king and queen and with king and rook against king; the VM and Node print the same |
| `js_calls.cpp` | Calls in the JS backend, where each Scinc function is a JS function: recursion deeper than JS calls may nest, a callee that returns to the runtime mid-call, function pointers, mutual recursion, `Wait` inside a callee; the VM, Node, the page and g++ print the same |
| `unused_values.cpp` | Postfix `++`/`--` and compound assignments whose value is unused (statements, `for` steps, left of a comma) are no longer copied out; forms whose value is used still give the old or new value; the VM, Node and g++ print the same |
| `comma.cpp` | The comma operator: `a, b` has `b`'s value, and three parts compile (both used to fail: no value, or an internal error); the VM, Node and g++ print the same |
| `assign_chain.cpp` | Assignments group from the right (`w+=u-=7`, `y+=x ? 10 : 20`) and can stand inside `?:` (`x ? y=4 : y`); all used to give wrong values; the VM, Node and g++ print the same |
| `cond_call.cpp` | function calls in `?:` branches and initializer lists (until 2026-12-07 the program ended silently, and global lists got the last call's value in every element); g++, the VM, `-native` and Node print the same |
| `cond_jump.cpp` | Conditions of `if`, `while` and `for` ending in a comparison compile to one compare-and-jump (`JGE`, `FJNLS`, ...); every comparison, `&&`/`||`/`?:` (not fused), operands through pointers and members; the VM, Node and g++ print the same |
| `const_operands.cpp` | Number literals as second operand go into the instruction (`ADDC`, `SHRC`, `FMULC`, `JGEC`, ...) instead of being read from the constant pool; constants on both sides, negative and largest values, floats that fit a 32-bit float and that don't; the VM, Node and g++ print the same |
| `native_events.cpp` | Event callbacks (`SetEventCallback`) when the program runs as compiled C (`Scinc -native`); `native_events.sh` types into its window in a virtual display with `xdotool`; the VM, `-native` and `-native-gcc` receive the same characters |
| `native_locals.cpp` | Stack words `Scinc -native` keeps in C locals and the ones it must leave in memory: addresses passed to functions, stack arrays, struct copies, chars next to ints, calls in loops, recursion, function pointers; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `cond_types.cpp` | `if`/`while`/`for` conditions that are a `double` or a `char` (until 2026-12-07 tested as a 4-byte int: `if(0.5)` was false, `while(s[n])` ran past the `'\0'`), on a stack filled with non-zero bytes; g++, the VM, `-native` and Node print the same |
| `dup_strings.cpp` | a string literal used again in `char*` initializer lists (until 2026-12-07 the repeat pointed at the next new literal: `b={"xx","zz","yy"}` after `a={"xx","yy","qq"}` printed `zz zz %s %s %s`); g++, the VM, `-native` and Node print the same |
| `printf_backslash.cpp` | backslashes printed by `printf` and `fprintf` (until 2026-12-07 taken as escapes a second time: `"back\\slash"` printed `backslash`); g++, the VM, `-native` and Node print the same |
| `ptr_chain.cpp` | declarations with more than one `*` (`int** pp`, `char** argv`, `int*& r`, `char* a[]` parameters, `int m[2][3]`, `typedef int** T`, `typedef int Row[3]`, `sizeof(char**)`; until 2026-12-07 each needed an intermediate typedef) and `->` through a reference (`arr[i]->v`, `pp[0]->v`; until 2026-12-07 reads and stores hit the wrong memory); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `comma_decl.cpp` | several names in one declaration (`int a=1, b, *p=&a, m[3];`, struct fields `int x, y;`, `for(int i=0, j=10; …)`), with `*`, `&` and sizes per name as in C; until 2026-12-08 each name needed its own declaration; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `comma_args.cpp` | a comma expression in parentheses as a function argument (`printf("%d", (3,4))`, `Add((1,2),3)`, `V::Twice((1,2),3)`); until 2026-12-08 the compiler hung or refused the call; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `not_char.cpp` | logical not on a `char` and a `float` (`!s[i]`, `!c`, `!f`; until 2026-12-08 "! operates only on bool/int values") and on a `float` constant (`!0.5` gave 1); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `conversions.cpp` | implicit conversions between `int`, `char`, `float` and function pointers: `f+=i`, `i+=f`, `return s[i]` from an `int` function, `F('d')` for a `char` parameter, `0` for a pointer parameter, `char`<->`float`, `Fn f=Sq;` (until 2026-12-08 each was refused), and `c+=1` on a `char` (compiled, but left `c` unchanged); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `char_incdec.cpp` | `++` and `--` on a `char`: variables, globals, array elements, struct fields, `char&` parameters, `(*p)++`, prefix and postfix values (until 2026-12-08 "Unimplemented user-def increment/decrement operator"); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `char_signed.cpp` | a `char` is signed: `char c=-1`, `char b=200`, `'\xe9'`, `127+1`, `int`→`char` truncation, as parameter, return value, global and array element, compared, shifted and converted to `float` (until 2026-12-08 a `char` read 0..255, and `c=='\xe9'` was false); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `unsigned_char.cpp` | `unsigned char` (0..255) and `signed`: variables, parameters, return values, casts between `char` kinds, wrap-around, arrays, pointers, struct fields, and a UTF-8 decoder with `(unsigned char)s[i]` (until 2026-12-08 refused); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `frame_align.cpp` | functions whose 1-byte `char` temps made the frame size not a multiple of 4: Node read stack ints from the wrong bytes (16-bit samples from a `char` buffer, as in `sound/filter.cpp`); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `const_int.cpp` | `const int N=4;` as a named constant: array sizes, `case` labels (also `case -1:`, `case 'a'+1:`), shadowing, `const` ignored elsewhere (`const char*`, `const&`, `f() const`); a constant passed to a `const int&` parameter (read 0 before); until 2026-12-09 `int a[N]` was refused; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `const_float.cpp` | `const float`/`const double` as named constants, folded at compile time: made from other constants, mixed with ints, passed by value, by `const float&`, to an `int` parameter (a float constant there passed its low bits before) and to `sin`; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `enum.cpp` | `enum` in the C way: enumerators are `int` constants, the name an `int` type; explicit, implicit and computed values, anonymous enums, declarators after the body, `enum Color c;`, array sizes, `switch`, a local enum (until 2026-12-09 refused); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `cond_jumps.cpp` | `&&` and `||` on top of an `if`, `while` or `for` condition compiled to jumps, one compare-and-jump per comparison as with nested `if`s (until 2026-12-09 each operand became 0 or 1 first, about 1.75 times as slow); short-circuit order and call counts, mixed and nested operators, `double` and `char` operands; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `ptr_arith.cpp` | pointer comparison (`==`, `<`, ...), `p-q`, `p+n`, `n+p`, `p-n`, `p+=n`, `p-=n`, arrays as pointers (`arr+10`), for `int`, `char`, `double` and struct elements, struct members, 2D rows, arrays of pointers, `int*&` (until 2026-12-09 refused); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `char_unary_switch.cpp` | unary `-` and `~` on `char`, `signed char` and `unsigned char`; `switch` on a `char` (letters, a negative case, fall-through, `default`), an `unsigned char`, an array element, `-c` and a constant (until 2026-12-09 an internal error and "Only integral expressions are supported as switch key"); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `overload_types.cpp` | overloads differing only in parameter types: `int`, `double`, `char`, `unsigned char`, pointers, references, member functions, declared before and defined after `main` (until 2026-12-10 "Function already defined"); the overload needing the least conversion wins; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `default_args.cpp` | default argument values: numbers, characters, strings, a null pointer, named constants and enumerators, constant expressions; declared before and defined after `main`, with overloads, recursion and member functions (until 2026-12-10 "Error in parameter declaration"); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `ctor_dtor.cpp` | constructors and destructors: when they run for locals, globals, by-value parameters, fields, arrays, member initializer lists, and on `return`, `break` and `continue` (until 2026-12-10 "data or function member definition unfinished"); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `ctor_temp.cpp` | constructors and a destructor defined outside the class; temporaries `Vec(1,2)` as initializers, arguments, return values and in assignments; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `array_init.cpp` | arrays sized by their initializer, `int a[]={1,2,3}`, `char t[]="ab"`, `int m[][2]`; two arrays with the same string; string rows of `char w[3][6]`; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `pp_if.cpp` | `#if`/`#elif` with expressions, `defined`, macros and C operators in them, nested and skipped blocks, `#  if` with spaces; g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `cond_ref.cpp` | `?:` with array elements, `*p` and fields as branches (crashed, #69), and branches of different types (`c ? v[i] : 0`); g++, the VM, `-native`, `-native-gcc` and Node print the same |
| `include_path.cpp` | `#include "..."` looked for in the folder of the including file (#78), so it runs from any folder; `-I dir`; headers in `include_path/`; the VM, `-native`, `-native-gcc`, Node and g++ print the same |
| `dynlib_path.cpp` | a dynlink library is looked for next to the header that declares it (#79): `term.h` without `TERM_DL`, from any folder; the VM, `-native`, `-native-gcc` and Node print the same |
| `return_copies.cpp` | return values and the copies removed around them (NRVO, results written straight into their destination, #82): a result assigned to an argument, several `return`s, recursion, method chains, a destructor; the VM (also `-inline=0`), `-native`, Node and g++ print the same |
| `dest_passing.cpp` | destination passing: `?:`, commas, unary operators, calls and user operators writing straight into their destination, and the cases where that must not happen early (`x = x + (c?1:2)`, `&&`, a global changed by the call, conversions, references); the VM (also `-inline=0 -rvo=0`), `-native`, Node and g++ print the same |
| `ptr_member_store.cpp` | an address stored into a field of an indexed struct element (`v[j].p=&pool[j*16]`; until 2026-12-07 the store was lost with optimization and writes through the pointer hit stray memory); g++, the VM, `-native` and Node print the same |
| `go_rules.cpp` | The rules of `go/go.h`: captures of a stone and of a string, suicide (refused unless it takes something), the simple ko rule, eyes, area scoring with a dead stone (found by `GuessDead`, toggled by a click), and the computer at a fixed number of simulations: taking stones in atari, passing to end a won game after the other side passed, playing on when behind; the VM and Node print the same |
| `gomoku_rules.cpp` | The rules of `gomoku/gomoku.h`: five in a row in all four directions and into a gap, no win across the edge, overlines (a win in Freestyle, not in Exactly five), and the computer playing its own five before blocking, blocking a four, an open three and a broken three, then a short game; the VM and Node print the same |
| `morris_rules.cpp` | The rules of `morris/morris.h`: move counts from the start (depths 1–4 equal the exact products 24…255024, depth 5 printed), mills and which men they may remove (only men outside mills, any when all are in mills), mills closed by moving, flying on and off, losing with two men or blocked, and the computer closing a mill against a threat and blocking one; the VM and Node print the same |
| `reversi_rules.cpp` | The rules of `reversi/reversi.h`: perft counts from the start to depth 8, all equal to the published ones (a pass counted as a move); a move turning over discs in three directions and taken back; a forced pass; the end of a game; the evaluation ranking a corner first; Hard's exact endgame search checked against a plain full search; the VM and Node print the same |

### Opening the pages: `../html_server.py`

`examples/html_server.py` serves the examples to a browser, on this machine or
another one:

    cd examples && ./html_server.py . 8000 0.0.0.0 8443

(arguments: folder, port, address — `0.0.0.0` takes connections from other
machines, the default `127.0.0.1` only from this one — and an https port; all
are optional).

- It serves only `.html` pages and `.cpp` programs; folder listings show only
  them and the folders that have them inside.
- A `.cpp` is compiled with `Scinc -js` on each request, so the page is
  always up to date; if it does not compile, the compiler's messages are shown.
  The compiling happens in a temporary copy of the folder made of symlinks,
  so nothing is written into the examples.
- With the https port, the same pages are served at `https://<address>:8443/`
  too. Browsers give a page the camera and the microphone only over https or
  from localhost. The certificate is self-signed (the browser asks once to
  accept it) and made on the first start as `html_server.crt` and
  `html_server.key` next to the script; git ignores both and the server does
  not serve them.

## perf_suite/ — VM and JS backend speed

Programs to time the VM and the JS backend (micro-benchmarks,
`asteroids/out_music`, `math/`, primes). The tools:
- `run.py` runs the programs with several Scinc builds and prints a table
  of times and speedups; `--js` times the JS backend under Node;
- `js_check.py` and `page_check.py` check JS backend changes for
  correctness, under Node and in headless Chrome.

`README.md` lists the programs. The reports (`report_*.md`) hold results:
- keeping the VM state in local variables, and switch against
  computed-goto dispatch;
- where the JS backend can be made faster;
- the JS backend changes made from that, step by step;
- computed-goto dispatch made the default in the builds;
- unused values (`i++;`, `s+=x;`) no longer copied out by the compiler;
- a comparison ending a condition compiled as the jump itself, and both
  peephole steps against the build before them;
- loops testing their condition at the end (tried and rolled back), and
  the three peephole steps against each other;
- which instructions read constants from the literal pool, and how often.
- the VM, JS, libtcc, gcc and g++ compared, with the known problems.

## checkers/ — checkers against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `checkers.cpp` | Checkers on an 8×8 board with Eastern European or English rules, chosen in the side panel. Each side is a human or the computer, so it plays human against computer, two humans, or computer against computer. A game starts with Start game; before that the settings change freely. During a game, changing a setting or pressing New game opens a dialog (End game / Keep playing) that pauses the game, and ending it goes back to setup. Click a piece, then where it goes; for captures that end on the same square by different routes, click the squares along the way. The panel has New game, Undo (takes back your last move and the computer's reply), the rules, who plays each side, the level (Easy, Medium, Hard), Flip board, and the move list (Eastern European `c3-d4`, `c3:e5:g3`; English square numbers `11-15`, `15x24`, which are drawn in the dark squares). The game ends when the side to move has no move, or in a draw on the third repetition or after 25 moves by each side with no capture and no man moved. **Giveaway** (a button; with either rules, and the title changes to GIVEAWAY): the same moves and compulsory captures, but the side that has no pieces left or is blocked wins. Keys: N new game, U or Backspace undo, F flip, Esc or right click drops the selection. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js checkers.cpp`) |
| `checkers.h` | The rules and the computer, without drawing: move generation (compulsory captures followed to the end, Eastern European flying kings that must land where they can capture again, a man crowned mid-capture going on as a king in Eastern European rules and stopping in English) and a negamax alpha-beta search that follows captures to the end. Giveaway has its own evaluation, in which a side's pieces (kings more) and its remaining moves count against it. Easy searches 2 plies with noise, Medium 6, Hard deepens for up to 2 s (7 or 8 plies from the start). Tested by `tests/checkers_rules.cpp` |

## chess/ — chess against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `chess.cpp` | Chess with all the rules: castling, en passant, promotion (a choice of four pieces over the board), check, checkmate, stalemate, and draws by threefold repetition, the 50-move rule and too little material to mate. Each side is a human or the computer. Setup, Start game and the End game / Keep playing dialog work as in `checkers/`. Click a piece and then its square, or drag it; the squares it can go to are marked, the last move is highlighted and a king in check glows red. The panel has New game, Undo, who plays each side, the level (Easy, Medium, Hard), Flip board, the pieces each side has taken with the material lead, and the moves in algebraic notation (`Nf3`, `exd5`, `O-O`, `e8=Q+`, `Qh4#`). The pieces are drawn as vector shapes. Keys: N new game, U or Backspace undo, F flip, Esc or right click drops the selection. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js chess.cpp`) |
| `chess.h` | The rules and the computer, without drawing: a 0x88 board with Zobrist keys, legal move generation, move names, draw detection, and a negamax alpha-beta search with a transposition table, quiescence on captures, check extension, null-move pruning and killer moves. The evaluation counts material, pawn structure (passed, doubled and isolated pawns), central pieces, rooks on open files and the 7th rank, king shelter in the middlegame and an active king in the endgame, and drives a lone king to the edge. Easy searches 2 plies with noise, Medium 4, Hard deepens for up to 3 s (6 plies from the start). Tested by `tests/chess_rules.cpp` |

## go/ — Go against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `go.cpp` | Go on a 9×9, 13×13 or 19×19 board. Captures, no suicide, the simple ko rule (the ko point is marked), passing; after two passes the computer guesses the dead stones (shown faded), you click strings to change that, and Accept score counts area (stones plus surrounded points) with a komi of 7.5. The computer resigns a hopeless game and passes to end a won one. Each side is a human or the computer. Setup, Start game and the End game / Keep playing dialog work as in `checkers/`. Click a point; a ghost stone shows where it goes, taken stones fade out. The panel has New game, Undo, Pass (Accept score while scoring), who plays each side, the level, the board size, the stones each side took (the score while scoring), the computer's own estimate of its chances, and the moves (`D4`, `pass`; columns skip I). Keys: N new game, U or Backspace undo, P pass. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js go.cpp`) |
| `go.h` | The rules and the computer, without drawing: a bordered board whose strings keep their stones in circular lists and count pseudo-liberties, which tell captures and suicide without searching; area scoring by flood fill; and a Monte Carlo tree search with RAVE: random playouts (that take a string the last move put in atari, save an own one, and never fill their own eyes) from the position, about 1000 a second on 9×9. New moves start with made-up results: captures good, the first two lines far from stones poor. Easy runs 400 simulations, Medium 2 s, Hard 5 s. A modest player, best on 9×9; on 19×19 it gets only about 160 simulations a second. Tested by `tests/go_rules.cpp` |

## gomoku/ — five in a row against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `gomoku.cpp` | Gomoku on a 15×15 board: Black moves first, and five stones in a row, across, down or diagonally, win. Rule: Freestyle (five or more) or Exactly five (an overline of six or more doesn't count). A full board is a draw. Each side is a human or the computer. Setup, Start game and the End game / Keep playing dialog work as in `checkers/`. Click a point; a ghost stone shows where it goes, the last stone has a red dot and the winning five a red line. The panel has New game, Undo, who plays each side, the level (Easy, Medium, Hard), the rule, and the moves (`h8`, `g9`). Keys: N new game, U or Backspace undo. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js gomoku.cpp`) |
| `gomoku.h` | The rules and the computer, without drawing. Every line of five points on the board is a window, and the counts of black and white stones in each are kept up to date as stones come and go: their sum is the evaluation, and a move's worth (the windows it makes and blocks) orders the search. Moves are tried only near stones; a win is always taken and a five the other side could make next always blocked; alpha-beta searches the best 10–12 of them. Easy searches 2 plies with noise, Medium 4 (under 0.2 s), Hard deepens for up to 2.5 s (6–7 plies). Tested by `tests/gomoku_rules.cpp` |

## morris/ — Nine Men's Morris against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `morris.cpp` | Nine Men's Morris on the usual board of three nested squares (points a1..g7). The sides take turns placing their nine men, then moving them along the lines; three in a row make a mill, which removes one of the other side's men (not one in a mill, unless all are). With Flying on, a side down to three men may jump to any free point. A side loses with two men left or no move; the same position three times, or 50 moves by each side with nothing placed or removed, is a draw. Each side is a human or the computer. Setup, Start game and the End game / Keep playing dialog work as in `checkers/`. Click a point to place a man; click a man, then where it goes; after a mill the removable men are ringed and you click one (Esc or right click takes the move back). The panel has New game, Undo, who plays each side, the level (Easy, Medium, Hard), Flying, a tray with the men still to place and each side's count, and the moves (`d6`, `a1-a4`, `a1-a4xd7`). Keys: N new game, U or Backspace undo. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js morris.cpp`) |
| `morris.h` | The rules and the computer, without drawing: placing, stepping and flying moves with one move per man a mill may remove, Zobrist keys and repetition, and a negamax alpha-beta search with a transposition table and move ordering (removals, blocking the other side's open mills). The evaluation counts men, closed and open mills, crossing points while placing, and blocked men and free steps once the men move. Easy searches 2 plies with noise, Medium 4 (at most 2 s), Hard deepens for up to 3 s (6 plies from the start). Tested by `tests/morris_rules.cpp` |

## reversi/ — Reversi (Othello) against the computer (intrinsic `graphics.h` + `../../ws.h`)

| File | What it does |
|------|--------------|
| `reversi.cpp` | Reversi on a green 8×8 board. Black moves first; a disc must close a line of the other colour, which turns over. A side with no move passes, which the move list shows; when neither can move, the side with more discs wins. Each side is a human or the computer. Setup, Start game and the End game / Keep playing dialog work as in `checkers/`. The legal squares are marked with dots (Show moves: On/Off, or H), a disc under the mouse shows where it would go, the last move has a red dot, and the turned discs flip over one after another outward from the new one. The panel has New game, Undo, who plays each side, the level (Easy, Medium, Hard), Show moves, the disc counts and the moves (`d3`, `c4`, `pass`). Keys: N new game, U or Backspace undo, H hints. `-x2` opens a window twice as big. Runs as a page too (`Scinc -js reversi.cpp`) |
| `reversi.h` | The rules and the computer, without drawing: a 10×10 board with a wall, legal moves tried corners first, flips taken back with a stack, and a negamax alpha-beta search. The evaluation weighs the squares held (corners most; the squares next to an empty corner count against), mobility, and the discs late in the game. Easy searches 2 moves ahead with noise, Medium 5 (under a second), Hard deepens for 3 s and plays the last 12 moves perfectly, searching to the end of the game. Tested by `tests/reversi_rules.cpp` |

## sectorly/ — a small vector editor (intrinsic `graphics.h` + `../../ws.h`)

Pictures are built on a 64×64 grid from two primitives, each a directed stroke
whose filled body lies to the right of its direction: an axis-aligned line
with an attached square, and a quarter arc whose body is the pie, the corner
outside it, or the lens between the arc and its mirror. There is a 16-colour
palette (entry 0 is transparent) for fills and outlines.

| File | What it does |
|------|--------------|
| `primitives.cpp` | Static gallery of every primitive kind, with red arrows marking stroke direction; saves `primitives.png` |
| `sectorly.cpp` | The editor (`Scinc sectorly.cpp [file.svg]`). Drag to draw: near horizontal/vertical gives a line, near diagonal gives a sector. Select by click or rectangle; move, Ctrl+drag copy, copy/paste, duplicate, rotate 90° (R/Shift+R), delete, undo/redo; PgUp/PgDn move the selection in draw order (a scattered selection is gathered into a block first); an Edit tool (E) drags primitive ends, re-snapping to a line or sector; mouse-wheel zoom and middle-drag pan (Home fits); double-click a swatch to edit that palette colour with linked RGB/HSL sliders and a 2D square over the two channels the radio-selected one leaves free (saved in the SVG, undoable); resizable window at scale 2 (Scinc cannot resize a render target, so the window re-lays out while it fits its render target and is recreated only when it grows past it); a tool panel for palette and sector mode. Ctrl+S exports SVG with the model kept in an XML comment, and Ctrl+O loads it back. `-selftest` runs a non-interactive check |

## opengl/ — hardware 3D via a native shared-library wrapper

`scgl.h` wraps OpenGL 1.x (fixed function, display lists, lighting, textures,
`gluPerspective`/`gluLookAt` reimplemented without GLU), GLSL shaders, render-to-texture (float textures + framebuffer objects, `glwReadPixelsF` read-back) plus an SDL2 window with keyboard/mouse input. It
follows the `[[scinc::dynlink]]` + `ScincBoundCall` pattern of
`examples/video/opencv_cam_in*` and `examples/dynamic_native/fileio_wrap.cpp`:
one `WRAP(...)` list in `scgl.h` is both the Scinc-side declarations and,
compiled from `scgl_dl.cpp`, the exported native wrappers. Build the library
once with `./build_so.sh` (needs `libsdl2-dev libgl-dev`).

In a page (`Scinc -js prog.cpp`, then open `prog.cpp.html`) the same
functions come from `scgl_dl.js`, which `Scinc -js` embeds in place of the
`.so`. It does OpenGL 1.x on WebGL 2:
- One shader does the fixed-function work: lighting, colour material, fog
  and texture modes. Matrices, immediate mode, display lists and wide lines
  are handled in JS.
- GLSL 1.20 shaders are translated to GLSL ES 3.00, and the shader files of
  `glwLoadProgram` are embedded in the page.
- The window is a canvas on the page. Full screen resizes it, as a window
  would be resized.
- `glwSaveBMP` downloads the picture.

Every program below runs in the page. The ones with a fixed start (gears,
gears_glsl, tubes, boing, func_graph_3d, lavalamp, ocean, raytrace_gl and
the ophiura ones) look the same as with the VM side by side, apart from the
moment of the animation. flurry, ifs, viscous_fingers and
differential_growth start from random settings. `claude/tests/scgl_js.cpp`
compares the two as numbers.

| File | What it does |
|------|--------------|
| `gears.cpp` | The classic glxgears: three lit gears in display lists, resizable window, FPS every 5 s. Arrows / mouse-drag rotate the view, `z`/`Z` roll, Esc/Q quit |
| `gears_glsl.cpp` | The glxgears scene with per-pixel lighting from inline GLSL: warm key, cool fill and rim lights; coloured metal (Schlick Fresnel tints highlights and reflections), reflections of a procedural photo studio, lathe-turned front faces (concentric grooves with an anisotropic Kajiya-Kay highlight, antialiased with `fwidth`), ACES tone mapping + gamma, gradient backdrop, 4x MSAA. Tooth faces carry their own normals since shader varyings are always interpolated. Arrows/drag rotate, `z`/`Z` roll, wheel zoom, `L` key-light orbit, space pause, `H` home, `F` fullscreen, `S` save |
| `tubes.cpp` | "3D pipes": glossy tubes grow cell by cell through a 14^3 grid, mostly straight, turning at random into free cells with ball joints, never crossing; boxed-in pipes get a cap and a new pipe starts in a new colour; a full scene holds for 2.5 s and starts over. Unit cylinder / sphere display lists placed with translate-rotate-scale, newest segments grow smoothly; per-pixel inline-GLSL lighting (key/fill/rim, Fresnel studio reflections, ACES), gradient backdrop, 4x MSAA. Drag orbit, wheel zoom, `[`/`]` pipes 1..8, `-`/`+` speed, `N` new, space pause, `H` home, `F` fullscreen, `S` save |
| `flurry.cpp` | Port of xscreensaver's **Flurry** (Calum Robinson, BSD license kept in the file): a tumbling star emits smoke puffs towards orbiting sparks, puffs feel every spark's gravity, drag and widening, and are drawn as motion-stretched quads with an animated 8x8 speckled-smoke texture atlas, blended additively over the fading previous frame. Scalar code path translated line by line (physics, 13 colour modes, all 7 presets, texture generation); the particle simulation runs in Scinc at ~50 fps for every preset, including 64-stream "insane". Frames persist through a screen texture (`glCopyTexSubImage2D`) since a swapped back buffer isn't guaranteed to survive. Verified side by side against the original binary. The smoke texture generator lives in `flurry_texture.h` (with the BSD notice), shared with `ophiura_flurry.cpp`. Keys `1`-`7` presets (water, fire, psychedelic, rgb, binary, classic, insane), `R` random, `F` fullscreen, `S` save |
| `ophiura_flurry.cpp` | The brittle star drawn in Flurry's style: same arm walk and colours as `geometry/ophiura.cpp`, but every bead is a Flurry smoke puff (animated smoke-atlas quad stretched along its motion since the last frame, additive over the fading previous frame), with a brighter core along the segment bands and smoke shed from the arm tips that drifts, widens and fades. A subtractive `glBlendEquation` step clears the 8-bit fade residue, so trails die out to pure black. Keys `-`/`+` arms, `[`/`]` trail length, `T` tip smoke, `C` clear, space pause, `F` fullscreen, `S` save |
| `ifs.cpp` | Port of xscreensaver's **ifs** (MIT-style notice kept): 3 mutating lenses (rotation/scale/translation) drawn by the chaos game, multi-colour mode with a smooth cyclic colour map, all following the original. Each point is a soft round spot with the `ophiura_2d` Circle profile, rendered as a point sprite shaped in an inline shader (`gl_PointCoord`), so Scinc writes only x, y per spot: ~19.7k spots at ~115 fps. Additive "glow" mode shows the fractal's density; `G` switches to the original's flat look. Click/`N` new lenses, `-`/`+` functions 2..6, `[`/`]` detail, `,`/`.` spot size, `M` multi-colour, `C` colours, `T` trails, space pause, `F` fullscreen, `S` save |
| `boing.cpp` | Port of xscreensaver's **boing** (jwz's notice kept), the Amiga Boing demo: flat-shaded red/white ball bouncing and spinning in the purple grid room, shadow on the back wall, CRT scanlines, the original's physics (run in sub-steps at its 30 ms tick so speed matches on any display) and projection; verified side by side with the original. Plus what the original apologises for lacking: a synthesized boing on every bounce (pitch-dropping thump + knock), panned to the side it hits. `O` smooth, `L` lighting, `N` scanlines, `P` spin, `A` sound, `-`/`+` speed, drag rotates, `H` home, space pause, `F` fullscreen, `S` save |
| `lavalamp.cpp` | A lava lamp after xscreensaver's **lavalite** (jwz's notice kept): the 4 lamp styles (classic, giant, cone, rocket with fins), blob physics (groups of 4 metaballs on parabolic arcs with a leader, static pool and top blob), colours and lights follow the original. Instead of its CPU marching cubes, the glass is drawn with an inline fragment shader that ray-casts the same metaball field per pixel (surface at 0.3, glass fade-out, smooth normals) from 18 metaballs passed as uniforms, at the vsync limit; the same pass adds the specular glass reflection from the original's TODO list. Verified side by side with the original. `1`-`4` style, `B` launch a blob, `-`/`+` blob frequency, `G` glass reflection, drag orbit, wheel zoom, space pause, `H` home, `F` fullscreen, `S` save |
| `viscous_fingers.cpp` | **Saffman–Taylor** viscous fingering screensaver: a runny fluid pushed into a viscous one in a Hele-Shaw cell, simulated entirely on the GPU in float textures (render-to-texture). Darcy flow with concentration-dependent mobility (viscosity ratio M = e^lnM) and a noisy gap; pressure by 4-colour SOR on an isotropic 9-point stencil, warm started; concentration by semi-Lagrangian RK2 advection with Catmull-Rom sampling plus diffusion; adaptive time step from a two-level max-speed reduction read back each frame. Radial cell (768², branching tip-splitting flowers) or linear channel (960x200, competing fingers); injected fluid coloured by arrival time. Patterns run until breakthrough, hold, fade, and restart with random parameters and palettes. ~60 fps radial on Iris Xe. `N` new, `M` radial/channel, `[`/`]` viscosity ratio, `,`/`.` finger width, `-`/`+` speed, `C` colours, space pause, `F` fullscreen, `S` save. `Scinc viscous_fingers.cpp [w h]` |
| `differential_growth.cpp` | **Differential growth**: a closed thread that keeps growing and pushes itself away, so it folds into brain-coral strands that fill the plate at an even spacing. Points are pulled to their neighbours' middle and by springs to them, pushed from other parts of the thread within the repulsion radius (hash grid), and edges with room around them split at random, so growth happens at the free edge instead of crushing what is packed. Simulated in Scinc (up to 5000 points, ~25 ms a step at the end); the loop's inside is filled through the stencil buffer (even-odd triangle fan), the thread is a glowing strip coloured by where along the first loop each point came from. Fills the plate in about a minute, holds, fades, starts again. **Curly cord** mode: a white cord that starts as a loop in the middle, grows everywhere there is room with bending stiffness (long smooth meanders, Catmull-Rom smoothed) and has little loops (curl points keep extra room and are drawn as a prolate trochoid that crosses itself). Plates: circle, square, heart (Inigo Quilez's sdHeart). `N` new, `M` coral / curly cord, `D` filled / thread / thin line, `C` colours, `B` circle / square / heart / no plate, `-`/`+` speed, space pause, `F` fullscreen, `S` save. `Scinc differential_growth.cpp [w h]` |
| `raytrace_gl.cpp` + `fullscreen.vert` + `raytrace.frag` | GLSL port of `graphic/raytrace.cpp`: the same metal still life ray traced per pixel in a fragment shader on a fullscreen quad, in real time. Scinc owns the scene and camera and passes them as uniforms; the camera orbits and the cube pirouettes on its vertex. Mouse drag orbit, wheel zoom, space pause, `H` home (the exact `raytrace.cpp` view), `1`-`4` AA level, `F` fullscreen, `S` save `raytrace_gl.bmp`, `R` reload shaders (edit the `.frag` while it runs). `Scinc raytrace_gl.cpp [w h]` |
| `ocean.cpp` + `ocean.frag` | Open sea under a procedural sky, ray marched per pixel in a fragment shader, from dawn through a moonlit night. Scinc builds 12 Gerstner waves from the wind (Pierson-Moskowitz peak wavelength, choppiness and foam rising with wind speed, phases advanced by `w = sqrt(g k)` so wind changes never make the sea jump), moves the sun and moon, and integrates sunlight through the same Rayleigh + Mie atmosphere as the shader for the sun colour, cloud lighting, sky ambient and exposure. The shader marches the wave height field, inverts the Gerstner shift with Newton steps, and shades the water with Fresnel sky reflection, sun or moon glitter from a Cox-Munk slope distribution (detail too fine for the pixel is filtered out and turned into glitter roughness, so the far sea does not alias), light through the crests and Jacobian foam; sky with drifting clouds, sun disc, moon and stars. Water reflections come from a 256x96 sky panorama rendered each frame by a first pass and copied to a texture. Drag look, wheel eye height, `[`/`]` time of day, `T` time lapse, `-`/`+` wind 2..20 m/s, `,`/`.` turn the wind, `C` cloud cover, `B` boat mode (the camera rides the swell, computed in Scinc), space pause, `H` home, `F` fullscreen, `S` save, `R` reload the shader. 960x540 at the vsync limit on Iris Xe; 1080p about 36 fps there, 84 fps on the RTX 2050 (`nvrun`). `Scinc ocean.cpp [w h]` |
| `func_graph_3d.cpp` | OpenGL version of `geometry/func_graph_3d.cpp`: an animated surface z = f(x, y) evaluated in Scinc each frame, drawn as a lit height field with a wireframe on top via vertex arrays (one `glDrawElements` for the fill, one for the wire). Keys `1`-`5` pick the function (ripple, egg crate, sinc, two-source interference, saddle), `M` fill/wire mode, `C` slope/height colours, `-`/`+` grid 20..160, mouse drag orbit, wheel zoom, space pause, `H` home, `F` fullscreen |
| `ophiura.cpp` | OpenGL port of `geometry/ophiura.cpp`, the wriggling brittle star. Arm motion and colours are computed exactly as in the original, but each of the ~800 beads is a real lit sphere (display list) resting on a procedurally textured seabed (mipmapped + anisotropic), with soft blob shadows cast away from the light, fog and 4x MSAA. Top view by default, mouse drag orbits into 3D, wheel zoom, `-`/`+` arms 3..10, `B` seabed blue-grey (as the original displays) / sand, space pause, `H` home, `F` fullscreen, `S` save `ophiura.bmp` |
| `ophiura_tube.cpp` | The same brittle star with smooth tube arms: each arm's bead positions become the centreline of one tube mesh (rings of 16 vertices, radius and colour per ring from the original's thickness and band formulas, rounded end caps), rebuilt by Scinc every frame and drawn with a single `glDrawElements`. Same controls as `ophiura.cpp`; runs at the vsync limit even with 10 arms (~22k vertices per frame) |
| `ophiura_2d.cpp` | Faithful 2D port of `geometry/ophiura.cpp`: every one of the original's soft round spots (`g.Circle`: body, shadow, highlight; ~2400 per frame) is one quad whose round soft edge is computed per pixel by a small GLSL shader (embedded in the source as string literals), using the native `Circle(x, y, R, W, A, col)` profile measured from the interpreter (ring radius R, half-width W, linear fade over A). Same arm walk, colours, opacities and draw order; matches the original frame for frame (RMSE 2.9% at t = 10) but stays smooth at any size. By default the arms are walked in 2x finer steps (~4.9k spots), which smooths the beaded outline; shadow/highlight opacity is rescaled to `1-(1-a)^(1/k)` so the overlaps add up to the original's; `[`/`]` set density 1, 2 or 4 (1 = the original exactly). `Scinc ophiura_2d.cpp [t]` freezes at time t; wheel zoom, `-`/`+` arms, `B` background, space pause, `H` home, `F` fullscreen, `S` save |

Shaders: `glwLoadProgram(vsFile, fsFile)` / `glwCreateProgram(vsSrc, fsSrc)`
compile and link a GLSL program and return its id, or 0 after printing the
compiler log; then `glUseProgram`, `glGetUniformLocation`, `glUniform1i/1f..4f`,
`glUniform1fv/3fv/4fv`, `glUniformMatrix4fv`. The GL 2.0 entry points are
resolved at runtime (`SDL_GL_GetProcAddress`), so no extra libraries are
needed. Run on the discrete GPU with `nvrun Scinc raytrace_gl.cpp`
(`__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia`).

Small shaders can live in the Scinc source as string literals: adjacent
literals concatenate and `\n` works, so `char* fs = "#version 120\n" "...\n";`
then `glwCreateProgram(vs, fs)` (see `ophiura_2d.cpp`); bigger ones such as
`raytrace.frag` stay in files for `glwLoadProgram` and live reloading.

Vertex arrays: `glwVertexArray(size, v)`, `glwNormalArray(n)`,
`glwColorArray(size, c)`, `glwTexCoordArray(size, t)` point GL straight at
Scinc `float[]` data (read in place as `GL_DOUBLE`), then `glDrawArrays` /
`glDrawElements(mode, count, int* indices)` and `glwDisableArrays()`. Set the
arrays right before drawing each frame. A wrapped call costs ~0.1 us, but a
mesh of 26k vertices drawn with `glVertex*` still means ~100k calls per frame;
with arrays `func_graph_3d` went from 14 to 48 FPS at 160x160.

Notes: Scinc `float` is a native `double`, so array arguments (`glLightfv`,
`glMaterialfv`, `glLoadMatrixf`...) take a Scinc `float[]` and are converted
in the wrapper. Functions that would return pointers or use out-params are
renamed with a `glw` prefix (`glwGetString(name, buf, len)`,
`glwGenTexture()`, `glwTexImage2D(w, h, int* argb)`).

All examples compile and run. The `simple/` ones just print; `sound/` plays
audio; `graphic/` opens a window (needs a display).

## Scinc quirks these examples work around

Found empirically while writing and running these:

- Only `int`, `float`, `double`, `char` types exist — no `long`, `short`,
  or `unsigned`. (`factorial.cpp` stops at 12! to stay within 32-bit `int`.)
- Array sizes must be literal/macro constants, not `const int` — hence
  `#define N 100` in `primes.cpp`.
- No comma-separated declarations with initializers (`int a = 0, b = 1;`
  fails) — declare each variable on its own line.
- A `char` array element read directly in a boolean context
  (`if (sieve[i])`) is currently always truthy, so `primes.cpp` uses an
  `int` sieve. Scalar `char`, `int` arrays, and explicit `!= 0` are fine.
- No `rand()`/`srand()` (roll your own PRNG — `whitenoise.cpp` uses a small
  LCG) and no `usleep()` (pace loops with the `Time()` intrinsic instead).
- No `floor()`/`fabs()` either — `raytrace.cpp` defines its own. `sqrt`, `pow`,
  `sin`, `cos`, `tan`, `fflush`, and `malloc` are available, and structs are
  passed/returned by value (used for the vector math in `raytrace.cpp`).
- `sound.h` and `graphics.h` are intrinsics (not real files); windowing
  helpers like `Present()` come from the real `ws.h` at the examples root,
  so a program two levels deep includes it as `../../ws.h`.
- `float += int` fails (`y += 36` gives "Unknown or unsupported operator +=";
  write `y += 36.0`); int `+=`, including on struct members, is fine. No pointer arithmetic (`int* + int`;
  index a base pointer with an offset instead), and a `?:` that picks between
  two `char*` values crashes at runtime; use an `if`. A `?:` with a function
  call in either branch silently ends the program. Found in `sectorly.cpp`.
- Globals are not zeroed: the VM fills its memory with `0x12` at the start
  (small programs happen to get zeros), so a global array without an
  initializer must be cleared by code before it is read. Found in t2fc.
- A cast `malloc` result cannot go straight into an array element indexed by
  a variable (`a[s]=(int*)malloc(n);` gives "impossible type conversion from
  'void*' to 'int*&'"); assign it to a local pointer first. `malloc` grows the
  VM's memory and `free` does nothing, so allocate once and reuse.

## tui/ — a Turbo Vision style text UI (ANSI terminal)

A desktop in the terminal, with overlapping windows, pull-down menus, a status
line, modal dialogs and keyboard and mouse control. Scinc draws it all with ANSI
escape sequences. A small native library, `term_dl.so`, adds what Scinc lacks for
terminals: raw mode, reading a key with a timeout, the terminal size, the time,
directory listing and saving files safely, and for t2fc below copying, moving and
deleting files step by step and running programs.

The desktop can be a pattern or a vertical gradient of two colours picked in a
colour dialog (Options > Preferences in tvdemo, Options > Appearance in t2fc):
exact 24-bit colours a half cell apart, or, when the terminal has no 24-bit colour,
xterm's 256 (or its 16 with `TV_COLORS=16`) with a dither picked there: none,
Floyd-Steinberg error diffusion or ordered (an 8x8 Bayer matrix).

Run `./build_so.sh` once, then `Scinc tvdemo.cpp [file]` from this folder. The
same sources also build as native Linux programs (a separate project, tvdemo-native,
as for t2fc).

| File | What it does |
|------|--------------|
| `tv.h` | The framework: screen buffer that sends only changed cells, key and xterm mouse decoding, windows (move, resize by corners and edges, snap to half the screen on a side edge or zoom on the top one, zoom, cascade, tile; dialogs optionally resizable), menus, and button, check box, radio button, input line and list box controls |
| `tvedit.h` | The text editor: C/C++ syntax colours, selection by keyboard and mouse (Shift with the cursor keys, by words with Ctrl too; Alt+Shift selects a block of columns, which is cut, copied, deleted and pasted as a block, padding short lines with spaces; in t2fc F3 and Shift+F3 start selecting with the plain cursor keys, for terminals that keep Shift+Up and the like for themselves), the selected text, when within one line, lit wherever else it occurs on screen, more cursors (Ctrl+click, or Alt+click where the terminal keeps Ctrl+click as xterm does; Ctrl+Alt+Up and Down; Ctrl+D for the word and then its next occurrence; Edit > Cursors on lines; typing on a block types on each of its lines), at which the cursor keys, typing, Enter, Tab and copy, cut and paste all act, and which blink, overwrite mode (Ins; the editor draws all its cursors itself, as underlines when inserting and blocks when overwriting, except where the screen cannot underline: the Linux console, or `TV_UNDERLINE=0`, where the frame shows I or O), undo and redo, clipboard, find and replace, go to line, auto-indent, UTF-8. It keeps line ends and permissions, saves through a temporary file, warns about unsaved changes and about files changed on disk, and opens as read-only any file it could not save unchanged |
| `tvdemo.cpp` | File browser and editor windows, calculator, calendar, ASCII table, sliding puzzle and a dialog using every control |
| `term.h`, `term_dl.cpp` | The native terminal library. It restores the terminal on exit, on a crash and on most signals |
| `term_dl.js` | The same library for `Scinc -js`: under Node the real terminal and files, file jobs, running programs and the desktop's clipboard as `term_dl.so`; in a page a terminal emulator on a canvas, files kept in the browser and the browser's clipboard |

**In a browser.** Every build runs in a page: `Scinc -js tvdemo.cpp` (or
`tvdemo_raster`, `tvdemo_gfx`, `tvdemo_small`, `tvdemo_gl`, `tvdemo_gl_small`)
writes `tvdemo.cpp.html`. For the terminal build, `term_dl.js` puts a
terminal emulator on the page: a grid of cells on a canvas that takes the
space it has, with keys, the mouse and paste sent as an xterm sends them. The
zoom buttons change its font, so the grid gets fewer or more cells, and full
screen gives it the whole screen (see `tests/term_emu_js.md`). Files the
editor saves, and the settings, are kept in the browser, and the file dialog
shows them under `/home/<program>` (see `tests/term_dl_js.md`). Ctrl+V reads
the browser's clipboard if the browser allows it, and otherwise pastes what
was copied in the page; in the terminal build Ctrl+Shift+V pastes too.

**With Node.** `node tvdemo.cpp.js` runs the terminal build in the terminal
itself: `term_dl.js` does there what `term_dl.so` does (raw mode through
`stty`, real files, the desktop's clipboard).

`xfce4-terminal` and others may catch F1, F10 or Alt keys for their own menus. The
mouse and Ctrl+Q always work.

## t2fc/ — a two-panel file manager on the tui desktop

Panel windows in the manner of Midnight Commander, built from `../tui`: its
desktop, editor, hex viewer, theme editor and dialogs, and `term_dl.so` for the
file system. Build `../tui/build_so.sh` and this folder's `build_so.sh` (the
picture decoder `img_dl.so` and archives `arc_dl.so`) once (and `../opengl/build_so.sh` for the OpenGL
versions), then from this folder run `Scinc t2fc.cpp [left [right]]` in a
terminal. `t2fc_gfx.cpp`, `t2fc_raster.cpp`, `t2fc_small.cpp`, `t2fc_gl.cpp` and
`t2fc_gl_small.cpp` show the same thing in a graphic or OpenGL window, as tvdemo's
files of those names do. F1 shows every key.

**With Node.** `Scinc -js t2fc.cpp` writes `t2fc.cpp.js`; `node t2fc.cpp.js
[left [right]]` runs t2fc in a terminal with no native library: `../tui/term_dl.js`
does the terminal, the files, copying, moving, deleting and the trash, running
programs, the clipboard and the quick view's directory counts as `term_dl.so`
does, and looks the same as the VM's t2fc. `arc_dl.js` and `img_dl.js` are
stand-ins: archives are plain files and pictures are not shown (F3 shows them in
the hex viewer). The page `t2fc.cpp.html` runs too, on the files kept in the
browser, but has no file jobs or programs to run.

| Keys | What they do |
|------|--------------|
| Tab, Enter, Backspace, letters | Other panel, enter a directory, the parent; typing starts a quick search: a box on the panel's bottom line, and the cursor on the next name that starts with what is typed (Backspace takes a letter back; Esc, a cursor key, a click or a command ends it; Preferences sets whether case matters) |
| Insert, right click, `+` `-` `*` | Mark, mark by pattern, unmark by pattern, invert |
| Shift+keypad `+`/`-`, Alt+`+`/`-` | Mark or unmark the files with the extension (after the last dot) of the one under the cursor; case matters as Preferences > Case-sensitive file search says |
| F3, F4, Shift+F4 | View (pictures, text read-only, binary in hex; a folder as its folder tree; JSON and XML as a tree read by Python's parsers through `datatree.py`, when python3 is installed, with errors and warnings as rows where they occur: `n`/`p` go to them, `*` opens a whole branch; up to 4 tree windows, folder or JSON/XML, are open at once, and a 5th closes the oldest after a warning), edit, edit a new file |
| Ctrl+Q, Alt+Q | Quick view in the other panel: the picture, text or hex dump of the file under the cursor; for a folder, how many files and folders it holds and their size, counted in the background for up to 5 s (Options > Preferences sets the seconds; 0 turns it off) |
| F5, Shift+F5, F6, Shift+F6, F7, F8 | Copy, copy in the same directory under a new name, move, rename, make a directory, delete; with progress, Cancel, and questions before replacing |
| F2, Alt+Enter, Enter on an executable | Run a program (see below) |
| Ctrl+O | Terminal build: hide the desktop and show the terminal's own screen (earlier shell output and what run commands wrote); any key comes back |
| Ctrl+N | Another panel window (up to six), each with its own directories and modes |
| Alt+1..9, Alt+N, Alt+0 | Go to a window by number, from the Windows menu, or from the window list. Up to 12 windows are open besides dialogs, numbered 1..9, a, b, c; click a number on the menu bar to bring that window to the front |
| Ctrl+U, Alt+I, Ctrl+R, Alt+. | Swap panels, other panel here, reread, hidden files |
| Ctrl+C, Ctrl+Insert | The full path of the entry under the cursor to the clipboard (the archive's path inside an archive), or the names of the marked entries, one a line |
| F9, F10 | The menus, quit (as in MC; Alt+X quits too) |

Clicking a column title sorts by it; the Left and Right menus choose full or
brief listings, quick view and the sort order, and Command > Compare directories
marks the files that differ.

**Keyboard.** Options > Keyboard lists every command by window (Everywhere,
Panels, Edit and view windows, View windows, Picture windows, Hex view) with its
keys. Set and Add wait for a key to be pressed (keys the desktop keeps, as F9 and
Alt+menu letters, are refused), Remove takes the keys away, Default puts them
back. `!` marks a key two commands of one window share, `?` one a nearer window
uses for something else (Ctrl+R is Reread in the panels and Replace in an editor),
and the line under the list says which. Changes go to `t2fc.keys`; menus and the
status line show the keys as they are. In tv.h this is `TvKeyContext`,
`TvKeyCmd`, `TvKeysFile`, `TvStatusCmd` and the `CM_KEYS` command.

The status line follows the front window: the panels' F keys, a view or edit
window's, a picture window's, a dialog's. A click on a key there does what the key
does (tv.h: `TvStatusFor(context)` before `TvStatusAdd`, where the context is a
window type or `TV_ST_DESK`, `TV_ST_DIALOG`, `TV_ST_OTHER`, `TV_ST_ALL`, and the
`TvAppStatus` hook can name the front window's own). The graphic and OpenGL
versions need a local desktop; without one, over ssh for instance, they say so and
name `t2fc.cpp` to run instead.

**Pictures.** F3 on a picture opens a picture window, and quick view shows the
picture under the other panel's cursor. In a terminal they are drawn as tvdemo's
Mandelbrot is, two pixels a character cell with half blocks, in 24-bit colour
where the terminal has it; the graphic and OpenGL versions show them at their
real pixels (tv.h's `TvPixels`: the cells of a picture are marked, and the backend
asks the program for their pixels, which it blits, or keeps in a texture the cell
shader reads, so windows and menus in front still cover them). `img_dl.so` (`img_dl.cpp`) decodes them on threads of
its own, so the panels never wait for a big file: PNG, JPEG (turned upright by its
EXIF orientation), GIF and WebP (both animated), BMP, TGA, PSD, HDR and PNM, with
[stb_image](https://github.com/nothings/stb) (public domain, `stb_image.h` here)
and libwebp when it is installed. Shrinking averages all the pixels a cell
covers; clear parts show a checkerboard. In the window, `+` `-` or the wheel
zoom, `0` fits, `1` shows pixels 1:1, `w` fits the width of the window (and
keeps doing so for the next pages and pictures, until another zoom), arrows or
dragging move, Space and Backspace go to the next and previous picture of the
panel, Home and End to its first and last, and `r` turns it. With the mouse
over the bottom row of the window a bar shows there, as for videos: previous
and next file, a PDF's previous page, page number and next page, zoom out, the
zoom, zoom in, Fit, Width (the mode in use lit) and Turn; in a narrow window the
least needed parts go first.
The bottom line shows which of the panel's pictures it is, as `3/17`; they are
known by their extensions (any case). Options > Edit and view > Scan every file
also finds pictures and videos with other names by reading the start of each
file, a few at a time so that a big folder doesn't hold anything up; a turning
dash stands for the number until it is done.

**Videos.** When `ffmpeg` or else GStreamer (`gst-launch-1.0` and
`gst-discoverer-1.0`) is installed, MP4, MOV, MKV, WebM, AVI, FLV, WMV, MPEG and
MPEG-TS files are pictures too, without sound: `img_dl` runs it to decode the
video scaled down to raw RGBA frames on a pipe (480×360 at 12 frames a second
in the terminal, 960×540 at 20 in the graphic versions), and a thread of its own
reads them at the video's pace, each frame becoming the slot's picture in turn.
Videos play at their own frame rate (ffprobe finds it) but no faster than a cap
set in Options > Edit and view, separately for picture windows (12 by default)
and quick view (8): off, 8, 12, 24 or 30, kept as `video_fps` and
`quick_view_video_fps` in t2fc.cfg; the dialog notes when the session runs over
ssh or inside tmux/screen, where lower caps draw more smoothly. Quick view plays
them smaller (320×240) and over again; it stops when the
cursor moves on. In the picture window `p`, Enter or Space pauses and plays (PgDn and PgUp still
go to the next and previous picture or video), Left and
Right go 5 s back and on while the video fits the window, Down and Up a minute,
`,` and `.` 10 s, `<` and `>` a frame (pausing), Ctrl+Home and Ctrl+End to the start and end; the frame line shows the
time and length. A bar along the bottom of the video (to the start, 10 s back, a frame
back, play/pause, a frame on, 10 s on, the time, a slider to click or drag anywhere in the video,
the length) shows while the mouse is over it and for 3 s after a key; for that the
terminal reports pointer moves (tv.h `TvHover`, `EV_MMOVE`) while a video window is
open. Seeking starts ffmpeg
anew from that point. gst-launch cannot start in the middle, so with GStreamer the
frames up to that point are decoded and skipped (going back starts from the
beginning); its frames are the whole 480×360 with borders, gst-discoverer finds
the length and codec beside the playing, and hardware decoders are given the
lowest rank, since NVIDIA's takes seconds to start. With neither program these
files are ordinary binary files. `T2FC_VIDEO=ffmpeg`, `gstreamer` or `none` picks
one.

**PDFs.** A PDF opens in the picture window (and quick view) a page at a time,
drawn by poppler: `img_dl` opens `libpoppler-glib.so.8` at run time, as it does
librsvg (no headers needed), or, where that is missing, runs poppler-utils'
`pdftoppm` for each drawing (`pdfinfo` gives the pages and their sizes). The page
is drawn at 96 dots an inch, so 100% is its size on paper, as browsers show it.
Zoomed in past that, the part in view (and a margin around it) is drawn again at
the zoom on the slot's own thread, up to 16 times and 40 million pixels, and shown
in place of the page when it is ready. The thread then draws the pages before
and after, so turning to them is quick. PgDn and PgUp, `.` `,` `<` and `>` turn
the pages, Ctrl+Home and Ctrl+End go to the first and last. The arrows turn them
while the page fits the window; zoomed in, Down at the bottom of a page and Up at
its top go on to the next and previous page. Space and Backspace still go to the
next and previous file, and `r` turns the pages from then on. The bottom line shows the
page, the page count and the paper size in mm. `T2FC_PDF=poppler`, `pdftoppm` or
`none` picks one.

**Archives.** Enter goes into a zip, tar (plain, gz, bz2, xz, zstd), 7z, rar, iso,
deb and other archives as into a directory, and `..` leaves it; inside, view, quick
view, hex view and F5 copy work as anywhere, while editing, moving, deleting and
running are refused. F3 on an archive opens an archive window with its whole tree,
sizes and times: Enter views a file or shows a directory in the panel, F5 copies
it out. `arc_dl.so` (`arc_dl.cpp`, built by `build_so.sh`) does this apart from
term_dl, with libarchive opened at run time (`libarchive.so.13`); files the
picture decoder or editor must open are taken out to a temporary directory that
goes when t2fc ends. Listing a big compressed archive means reading all of it, so
the list is read on a thread of `arc_dl`'s own (`arc_prepare`): one not read
within 0.3 s gets a dialog with the entries so far, how much of the file is read,
and Cancel, and quick view shows the same without waiting, and stops the reading
when the cursor moves on. Options > Lynx-like motion makes Left and Right leave and
enter directories and archives.

**Programs and libraries.** F3 on an executable, shared library, object file or
static library shows what `readelf`, `objdump` or `nm` say of it, in a read-only
window ("Info: name") headed by the command that was run; quick view shows the
start of a shorter account. ELF files go to `readelf` (header, notes, dynamic
section, symbol versions, sections, segments and symbols, C++ names demangled),
Windows PE to `objdump -x` (imports and exports included), `.a` libraries to `nm`,
and Mach-O to `llvm-objdump`, as GNU objdump does not read it. LLVM's
`llvm-readelf`, `llvm-objdump` and `llvm-nm` stand in when binutils is missing;
with no tool for a file, it is viewed in hex like any binary file. Shift+F3 views any file as text,
or in hex if it is binary. Options > Edit and view > File type-aware turns the
special views of F3 and quick view (pictures, archives, programs) off: every file
is then text or hex.

**Folder tree.** F3 on a folder opens a window with the tree of the folders in it,
its branch open and the cursor on it. With Options > Panels > "F3 on a folder:
the whole tree" (off by default) the tree starts at `/` instead, open down to
the folder. Right and Left (or `+`,
`-` and Space, or a click on the arrow) open and close a branch, reading it only
then; Left on a closed one goes up to its parent. Enter, or a double click, takes
the active panel to the folder under the cursor. Esc or F3 closes the window.

**Staying in the folder on exit.** A program cannot change the folder of the
shell that started it, so, as Midnight Commander does with `mc-wrapper.sh`,
`t2fc/t2fc-cd.sh` defines a shell function `t2fc` that runs the `t2fc` launcher
found in PATH and then goes to the folder t2fc wrote to the file
`$T2FC_PWD_FILE` names. t2fc writes it only with Options > System > "Go to the
panel's folder on exit" on (off by default): the active panel's folder, or the
folder of the archive it is in. Source the file from `~/.bashrc` to use it.

**Colours over ssh.** tui uses 24-bit colour when `COLORTERM` says the terminal
has it, but ssh does not pass `COLORTERM` on by default. So when it is missing,
term_dl asks the terminal itself, which works through ssh too: the 24-bit DECRQSS
echo (xterm, kitty, foot, WezTerm...), the terminal's name from XTVERSION (VTE
terminals such as xfce4-terminal and GNOME Terminal never answer the first) and
DA2. Inside tmux those questions reach tmux, which turns 24-bit colours into 256
unless it knows the terminal around it has them, so there tui asks tmux for its
client's features instead and looks for `RGB`. tmux 3.4 does not add `RGB` for
VTE terminals by itself, even with `COLORTERM` set: put
`set -as terminal-features ',xterm*:RGB'` in `~/.tmux.conf` and attach again.
`TV_COLORS=24` or `TV_COLORS=256` overrides the guess; `TV_COLORS=16` sends only the
terminal's own 16 colours (taken to be the VGA ones): other colours go to the nearest
of them, and the gradient desktop is dithered over them.

**Running programs.** In a terminal, t2fc gives the terminal to the program, as MC
does: the desktop steps aside, the program runs with the real screen and keyboard
(Ctrl+C reaches only the program), and a key brings the desktop back. A graphic
window has no terminal of its own, so there the program runs in a new terminal
window that stays open until Enter: `$TERMINAL`, then `x-terminal-emulator`,
`gnome-terminal`, `konsole`, `xfce4-terminal` and others are tried, or Options >
Preferences names one (as `xterm -e`). In a terminal with a graphic desktop, the
Run dialog's "Run in a new terminal window" check box does the same, so that t2fc
stays usable meanwhile. A "Leave the window open when the
program ends" check box (in both builds) says whether such a window waits for Enter;
it starts as Options > System's wait-for-a-key setting. Both check boxes are saved in t2fc.cfg. Command > Open with the desktop hands the
file to `xdg-open`. File names are quoted for the shell, and the panels are read
again afterwards. The Run dialog's check boxes capture the program's stdout, stderr or
both: when it ends they open as new editor windows named after it (`make.stdout`,
`make.stderr`), not yet saved anywhere, and Save suggests the panel's directory.
The output goes through t2fc's own temporary directory (in `$TMPDIR` or `/tmp`),
which is removed as soon as it is read and when t2fc exits.

**Clipboard.** The editor's Cut, Copy and Paste use the desktop's clipboard
through `wl-copy`/`wl-paste`, `xclip` or `xsel`, so text goes to and from other
programs; Ctrl+V pastes its first line into an input line. With no display (over
ssh), a copy goes to the terminal as OSC 52, which most terminals and tmux (with
`set-clipboard on`) put on the local clipboard; paste then comes from the
terminal's own paste, and Paste in the editor uses what was last copied in t2fc.
Rebuild `../tui/term_dl.so` (`../tui/build_so.sh`) for this.

Input lines remember what was typed in them (Run, copy and move targets, new
names, patterns, Go to directory, the editor's Find, Replace and Go to line): Up and
Down go through it, as in a shell; the ▼ at the line's end, Ctrl+Down, Alt+Down or F4 drop
down the list of it; and `t2fc.hist` keeps it between runs.

Settings, including the directories of the panel window in front at exit, are kept
in `t2fc.cfg` as commented `key = value` lines that can be edited by hand while t2fc
is not running (yes/no options take yes or no; a key left out keeps its default; the
old one-line-of-numbers file is still read and rewritten in the new form); colour
themes are shared with tvdemo (`../tui/tvthemes.cfg`).

