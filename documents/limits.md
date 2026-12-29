# What it doesn't do

## What it hasn't got

- **The second serial port, I2C and SPI** aren't connected to anything. A program that uses them finds nothing there.
- **The video processor can't be updated** from the Agon, and nothing is sent to its own USB port. It is part of the emulator.
- **Its processor, the ESP32, isn't emulated.** Its program is Agon's own, and is compiled into the emulator. So another version of it can't be put in.
- Accents that wait for a letter, on some keyboard layouts, are only typed.

## What differs

- **The card is a folder** (`usage.md`). A program that reads its sectors itself needs a card's image instead.
- The eZ80's cycles are close to the real one's, and not always the same.
- **The video processor takes no time to draw**, so programs that draw a lot can be quicker than on a real one.
- **On the board, a program that never waits is 5% to 10% slower than a real one**, and fewer of its pictures are drawn. One that waits for the frame, or for a key, isn't. The PC has no such limit.
- Pictures are stretched to 1280 x 720 or less, so the edges of dots can be mixed.

## Old programs

**It has MOS 3.0.2 and version 2.16.0 of the video processor's program, and what fails on a real Agon with those fails here.** Some programs from before October 2023 were written for version 1, and version 2 changed what they rely on :

- `PLOT 64` to `67` are now relative to the last point, as in BBC BASIC. They were at the place given, as `68` to `71` still are. So a picture made of `PLOT 65`s is mostly off the screen.
- The clock in MOS's variables (from `1A`) is packed into 6 bytes, and was 8 bytes that weren't. A program that looks at the old seconds, at `21`, sees no time go by.

TurBoss's Tetris (`tetris.bin`, 8133 bytes, July 2023) does both : it shows three dots, and nothing falls.

## Not known

- **Which pins the second joystick has** was written from memory, and not checked with an Agon. The first's are from a description of one.
