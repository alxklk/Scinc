# demo48.bas - a small 48K demo: line art, attributes, a machine code
# routine that paints border stripes, and a BEEP tune.
# python3 mktap.py tapes/demo48.bas tapes/demo48.tap demo48 10
10 BORDER 0: PAPER 0: INK 7: CLS
20 FOR x=0 TO 255 STEP 6: PLOT 128,88: DRAW INK 1+INT (x/43);x-128,87: PLOT 128,88: DRAW INK 1+INT (x/43);x-128,-88: NEXT x
30 PRINT AT 10,7; PAPER 1; INK 7; BRIGHT 1;" ZX SPECTRUM 48K "
40 PRINT AT 11,7; PAPER 2; INK 6; FLASH 1;" RUNNING IN SCINC "
50 RESTORE 100: FOR i=1 TO 16: READ n: POKE 32767+i,n: NEXT i
60 RANDOMIZE USR 32768
70 RESTORE 110: FOR i=1 TO 8: READ p: BEEP 0.15,p: NEXT i
80 GO TO 60
100 DATA 243,33,0,0,125,230,7,211,254,43,124,181,32,246,251,201
110 DATA 0,4,7,12,7,4,0,-5
