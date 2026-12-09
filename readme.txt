Bit's Adventure - a platformer for the DTEK-V board
IS1200 Mini-Project, Group 72: Angelos Papaliolios, Yonatan Hadgu

A three-level side-scrolling platformer in C (plus some RISC-V assembly),
shown on a VGA monitor at 320x240. Collect coins, stomp enemies, avoid pits
and spikes, and reach the goal pole before time runs out.

HARDWARE
  DTEK-V board (RISC-V, 30 MHz) with USB cable, VGA monitor
  (a VGA-to-HDMI adapter also works).

BUILD AND RUN (course VM or any machine with the course toolchain)
  jtagd --user-start --config ~/.jtagd.conf   start the JTAG daemon (once)
  make                                        build main.bin
  dtekv-run main.bin                          upload and run   (or: make run)
  make clean                                  remove build files

WEB EMULATOR (no board needed)
  Open https://dtekv.fritiof.dev, load the same main.bin, and use the
  on-screen switches and KEY1.

CONTROLS
  SW0 right   SW1 left   SW2 run   SW8 pause
  KEY1 jump (hold for a higher jump) / start on the title screen

BOARD OUTPUTS
  7-segment: lives on HEX3, coins on HEX1-HEX0      LEDs: one per life

TOOLS (optional, Python 3, only to change the art)
  make assets                 sprites: assets/sprites.txt -> src/sprites_data.c
  python3 tools/gen_font.py   font -> src/font.c
  Levels are plain text in src/levels.c.

FILES
  src/, include/   our game code (hw.h lists every hardware address)
  boot.S, dtekv-lib.c/.h, dtekv-script.lds, softfloat.a   course files
