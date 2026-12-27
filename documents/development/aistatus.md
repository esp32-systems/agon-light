# Where it has got to

**Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board (27th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC and the board.** `../todo.md` has what is left, and `../validation.md` what was tried.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time.
- **Nothing GPL** : not FabGL, vdp-gl or fab-agon-emulator, not even to look something up.
- **No programs are in the repository** but MOS and BBC BASIC.

## Things that would catch you out

- agon-vdp is one C++ file to the compiler (`vdp_firmware.cpp`), and its names clash with FreeRTOS's. What needs those is in `vdp_board.cpp`.
- MOS is changed only if it is exactly the one that is here (`agon_rom.c`).
- MOS's text is sent to the video processor a byte at a time, and can be stopped by it. A program that seems slow to start is waiting for the link.
- BBC BASIC doesn't take quotes round a file's name, but MOS's `cd` and `load` do.
