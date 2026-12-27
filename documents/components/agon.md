# The machine

An Agon is two computers with a serial link between them, and nothing else shared. So it is here.

## The processor : `ez80`

`ez80_execute.h` is included by `agon_machine.c`, so that its memory accesses are built in. It has the Z80 and ADL modes, their mixtures (`.lil` and so on), and the eZ80's own instructions. `ez80_disassemble.c` and `debugger` are for the debugger.

It has to be quick for the board. The program counter is a pointer, and the cycles left are how far it is from an end, so a byte of an instruction costs nothing to count. Each instruction goes straight on to the next one's code. A jump asks where the memory is, and nothing else does : the chip's own 8K is copied into the memory when it is put there (`_MoveChip`). A and F are in registers. In ADL mode 24 bits are read and written in one go. The code is in the board's internal RAM, and its file is compiled with jump tables, which ESP-IDF turns off.

 `test/zex.c` runs ZEXDOC.

## The rest of its chip : `agon_ports.c`

The timers, the serial ports, the parallel ports (the joysticks, and the video's blank as an interrupt), SPI, and the 8K that can be anywhere.

## Time : `agon_machine.c`, `agon_run.c`

It runs in slices of 1200 cycles, 15,360 a second. That is about 7 bytes of the serial link. A slice is cut short where a timer or the link has something to say. `agon_run.c` keeps it in time, and in step with the display.

## The card : `agon_rom.c`, `agon_files.c`, `agon_card.c`

**A folder.** The start of each of FatFs's functions, in MOS, is changed to `ld a,n ; out0 (10h),a ; ret`. Nothing uses that port. `agon_files.c` then does what the function would have, with files on the storage, and puts what programs look at in FatFs's structures. The addresses are 3.0.2's, so it is only done if the MOS is the one that is here.

**An image.** `agon_card.c` is an SDHC card on the SPI port, and MOS is as it was made.

A program is started by giving MOS a `!boot.obey` that isn't on the card, for it to read when it starts.

## The video processor : `vdp`

The ESP32 isn't emulated (the owner, 26th December 2026 : it only has to do what it does).

| | |
| --- | --- |
| `firmware` | **Agon's own program**, version 2.16. The README there says what was changed |
| `library` | What it was written for, made here : FabGL's canvas, sprites, sound, keyboard, mouse and terminal, and what it uses of Arduino's |

- `vdp_task.cpp` : on the PC the program is a coroutine, which is gone to until it has nothing to do. On the board it is a task on core 1.
- `vdp_canvas.cpp` draws in 64 colours. `vdp_picture.cpp` makes the rows that have changed, with the sprites on them, and `vdp_scale.cpp` stretches them to the display.
- `vdp_sound.cpp` makes the sound's samples when they are wanted.
- A reset is thrown, as a C++ exception, from wherever the program waits, so that it gives back all that it has.
