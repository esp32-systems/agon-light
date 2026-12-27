# What was tried

26th and 27th December 2026. Nobody has listened to it, or played it with a real gamepad.

## The tests

`python3 source/tests/agon/run.py` : none is wrong. `development/tests.md` says what they check.

The eZ80 passes the 64 parts of ZEXDOC that a real one could, in Z80 mode. The other 3 use instructions that it hasn't got (`LD B,B`, which is a suffix here, and `SLL`). It was then made quicker for the board. Six million short runs of random instructions, in both modes with all four suffixes, left the same registers and memory before and after that. This shows that nothing was changed, but not that the first was right : ADL mode has only been checked by the tests above, and by the programs below.

## Programs, on the PC

They were started, and pictures of them looked at. None of them comes with the emulator.

- MOS, its commands, and BBC BASIC 1.06.
- Tetris, Rokky, Sudoku, 2048, Life, Sargon and Tiny BASIC, which are in machine code or C.
- Nova Star, Pizza Dash, Draegerman and Oregon Trail, in BASIC.
- A card's image, whose blocks MOS reads and writes itself.
- Forty short BASIC programs about sprites, sound, the palette, graphics, the clock and the keyboard.

The Windows version was only run under Wine : a BASIC program's picture is the same as Linux's.

## On the board

An ESP32-P4-PC, revision 1.3, by `control.py`.

| | Frames a second | Core 0 |
| --- | --- | --- |
| MOS, waiting | 60 | 64% busy |
| Rokky, Life, the sprites and the cube | 60 | 63% to 68% |
| Tetris, which never waits | 57 : 0.95 of real speed | All of it |
| Nova Star's start, in BASIC | 55 : 0.92 | All of it, at first |
| Sums in BASIC, without stopping | 54 : 0.90 | All of it |

A program that waits for the next frame has time to spare. One that never stops working is 5% to 10% slow, and then a third of the pictures are drawn. The video processor is on the other core, with 90% of that idle.
