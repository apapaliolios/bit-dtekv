"Bit's Adventure" - A three-level platformer for the DTEK-V board
===============================================================================
IS1200 Mini-Project, Group 72: Angelos Papaliolios, Yonatan Hadgu

A side-scrolling platformer written in C (and a little RISC-V assembly) for
the DTEK-V RISC-V board, shown on a VGA monitor (320x240, 8-bit colour).
Run and jump through three levels, collect coins, bump bonus blocks, stomp
enemies, avoid pits and spikes, and reach the goal pole before time runs out.


1. WHAT YOU NEED
   - DTEK-V board + USB cable, VGA monitor (or a VGA-to-HDMI adapter),
     or just a web browser for the emulator (section 3)
   - The course toolchain (riscv32-unknown-elf-gcc, jtagd, dtekv-run)
   - The course files, already included in this folder (from Lab 3):
       boot.S  dtekv-lib.c  dtekv-lib.h  dtekv-script.lds  softfloat.a


2. BUILD AND RUN ON THE BOARD (course VM / any machine with the toolchain)
   make                build main.bin, optimised with -O3
   make OPT=-O0        build without optimisation
   jtagd --user-start --config ~/.jtagd.conf      (once, if not already running)
   dtekv-run main.bin  upload and start           (or: make run)
   make clean          remove build output
   make VGATEST=1      VGA check: colour bars instead of the game


3. TRY IT IN THE WEB EMULATOR (no board needed)
   The game can be tested in the DTEK-V emulator at https://dtekv.fritiof.dev
   make                the same main.bin works on the board and in the emulator
   Then open the emulator in a browser, load main.bin and use its switches
   and KEY1 button as described in section 4.


4. CONTROLS
   SW0 on   walk right               SW1 on   walk left
   SW2 on   run (faster)             SW8 on   pause (the level clock stops too)
   KEY1     jump (hold for a higher jump) / start the game on the title screen


5. HOW THE GAME WORKS
   - 3 levels: GREEN HILLS (easy), NIGHT RUN (medium), FIRE CASTLE (hard).
   - Start with 5 lives (maximum 9). Every 100 coins gives an extra life.
   - Stomp enemies by landing on top of them (stomps in a row double the
     points); touching them from the side costs a life.
   - Touching an enemy, falling into a pit, touching spikes or running out
     of time costs a life and restarts the level.
   - 300 s per level.
   - Reaching the goal pole adds 10 points per second left. After 3 seconds
     the next level starts automatically; after the last level "YOU WIN!"
     is shown, then the title screen.
   - At 0 lives: GAME OVER, then after 3 seconds a new game at level 1.
   - The high score is kept until the board is reset or powered off.

   Scoring: coin 100, bonus block 50 (+1 coin), stomp 200/400/800/1600,
            time bonus 10/s.

   Board outputs
     VGA screen       game, score, coins, lives, level, time
     7-segment        HEX3 = lives, HEX2 = blank, HEX1-HEX0 = coins
     LEDs             one LED per life (LED0, LED1, ...)


6. CHANGING ART AND LEVELS
   Sprites  edit assets/sprites.txt (ASCII art + palette), then run
            make assets   (regenerates src/sprites_data.c and assets/preview.png)
            or convert a PNG:  python3 tools/png2c.py hero.png spr_hero
   Font     edit the glyphs in tools/gen_font.py, then run
            python3 tools/gen_font.py   (regenerates src/font.c, include/font.h)
   Levels   edit the strings in src/levels.c (15 rows, one character per tile;
            the legend is in include/level.h). Add a level with one line in
            g_levels[] at the bottom of src/levels.c.


7. SOURCE FILES
   src/main.c         start-up and the 60 Hz frame loop
   src/game.c         game states (title, playing, dying, level clear, game
                      over), rules, pause, high score, camera, screen text
   src/player.c       hero movement, jumping, animation
   src/enemy.c        enemy movement and behaviour
   src/physics.c      tile collision, shared by the player and the enemies
   src/level.c        tile map: loading, queries, drawing
   src/levels.c       the three level layouts
   src/vga.c          double-buffered VGA drawing: tiles, sprites, text;
                      colour-bar test (VGATEST=1)
   src/timer.c        interval timer interrupt (60 Hz): paces the frame loop
                      and the level clock
   src/irq.c          interrupt dispatch (called from boot.S)
   src/interrupts.S   enable_interrupt (mie + mstatus)
   src/input.c        switches and KEY1 with edge detection
   src/hud.c          7-segment displays and LEDs
   src/util.c         memset/memcpy (needed with -nostdlib), random numbers
   src/font.c, src/sprites_data.c   generated data (tools/gen_font.py,
                                    tools/sprites2c.py)
   include/           headers (hw.h holds every hardware address)
   tools/             sprite/font converters (Python; only needed to change art)
   boot.S, dtekv-lib.c/.h, dtekv-script.lds, softfloat.a   course files
