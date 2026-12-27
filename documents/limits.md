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

## Not known

- **Which pins the second joystick has** was written from memory, and not checked with an Agon. The first's are from a description of one.
