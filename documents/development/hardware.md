# The hardware

From the Agon's documents, and its MOS's source (`sources.md`).

- **An eZ80F92 at 18.432MHz.** 0 to 1FFFF is its own flash memory, with MOS in it. 40000 to BFFFF is RAM, and it has 8K more that can be put at the end of any 64K.
- **An ESP32**, which has the display, sound, keyboard and mouse. The eZ80 can only talk to it by a serial link at 1,152,000 baud, with the VDU's codes, most of them the BBC Micro's.

## The eZ80's pins

| | |
| --- | --- |
| B1 | The picture's blank, as an interrupt |
| B2, B4 and the SPI | The SD card |
| C0 to C7 | The joysticks : up, down, left and right, two bits each. The first has the odd one. 0 is held |
| D0 to D3 | The link to the ESP32. D3 is its "clear to send" |
| D4 to D7 | The joysticks' buttons, two bits each, the first having the odd one |
| UART1 | Also on port C, so a program can have it or the joysticks |

## A program

It is loaded at 40000, or at B0000 if it is one of MOS's commands. "MOS" is at 40 in it, then 0, and 1 if it is in ADL mode. MOS's functions are `rst.lil 08h`, with the number in A.
