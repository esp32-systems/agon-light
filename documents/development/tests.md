# The tests

`python3 source/tests/agon/run.py` needs `build/agon`, and nothing else. It runs on the PC, and GitHub runs it too. It makes its programs itself, and they leave what they find in files on the card. It checks :

- BBC BASIC's sums, and files : reading, writing, changing, adding to one, and MOS's `mkdir`, `copy`, `rename` and `delete`.
- Six modes, of each size and number of colours : a quarter of the screen filled, asked of the video processor and looked for in the picture.
- Typing, both joysticks, and the pitch of `SOUND`.
- A program in ADL mode : 24 bit sums, `mlt`, `ldir`, `mos_save`, and how fast it goes.
- A card's image, whose blocks MOS reads and writes itself.
- `control.py`, with registers, memory and the menu.

`run.py files sound` does some of them : `sums files pictures keys joysticks sound processor image controltest`.

`source/components/ez80/test/zex.c` runs ZEXDOC, which takes some minutes. Parts 50, 59 and 60 stop, as they use instructions that an eZ80 hasn't got, and so do those after them : it says so, and how to run the rest. `source/components/vdp/test/vdp.cpp` is the video processor without the rest.
