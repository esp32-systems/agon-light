# Using it

It is an Agon Light : an eZ80 at 18.432MHz with 512K, and a second processor that draws the pictures, plays the sound and has the keyboard. It starts in MOS, which is its operating system. `bbcbasic` starts BASIC.

## On a PC

```
make -C source/agon emulator
build/agon -storage games
```

It needs a C and C++ compiler, CMake and SDL3. `build/agon --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-storage <dir>` | Where the board's SD card is, on the PC |
| `-start <file>` | A program on the storage |
| `-card <file>` | A card's image, on the storage |
| `-allstorage` | The Agon's card is all of the storage |
| `-turbo` | The processor as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-press <text>` `-type <text>` | Hold the joysticks, or type, for tests. `--help` has an example |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the first 1M or the sound |
| `-headless` `-control [port]` `-debug` | No window, `control.py`, and start in the debugger |

## The Agon's card

| "Card" in the menu | |
| --- | --- |
| Its folder | **`/software/agon-light/card` on the board's SD card. On a PC, the folder `card`** where it is started, or in `-storage` |
| All the storage | Everything on the board's card, or in the PC's folder |
| A name | An image of a card (`.img`), as other emulators use. Choose one in the list of programs |

If the card has no `bbcbasic.bin`, the one that is here is used. The clock is the PC's, or on the board the network's.

## Starting a program

Type its name, as on an Agon, or choose it from "Program" in the menu, which Ctrl-F11 opens. A letter goes to the next name that starts with it. It starts :

| | |
| --- | --- |
| `.bin` | A program, or one of MOS's commands |
| `.bas` `.bbc` | BASIC |
| `.obey` `.txt` | A list of commands |
| `.img` | A card's image |

## Keys, joysticks and a mouse

The keyboard and mouse are the Agon's own. **Two USB gamepads are its joysticks.** "Arrows, space" in the menu makes the arrow keys, space and Return the first one as well.

"Keyboard" has 17 layouts. A program can change it too, as `SET KEYBOARD` does.

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The menu

Arrow keys move and change, and Return chooses. What you choose is kept in `agon.cfg`, which is in `/software/agon-light` on the board.

- **Program** and **Card** : above.
- **Processor** : "Turbo" gives it all the time that there is.
- **Volume** and **Speed**.

## The debugger

Scroll Lock stops it, and shows the eZ80's instructions, registers and memory. Addresses have six digits. `PC` and `PD` are the joysticks' ports.

| | |
| --- | --- |
| F7, F8 | One instruction, or over a `call` or `rst` |
| F9 | Stop at the address at the top, or not |
| F2 | Back to where it is |
| 0 to F | Type an address. With Shift, for the memory below |
| Up, Down | The memory, a screenful back or on |
| Tab | Hold it to see the picture |
| F1 | Restart |
| F5 or Escape | Go on |

Whether a number in the code has 16 bits or 24 depends on the mode, ADL or Z80. It shows them as they are now.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

`control.py try game.bin` puts a program on the board and starts it, which is quick when writing them.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
