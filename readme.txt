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
   make OPT=-O0        build without optimisation (performance analysis)
   jtagd --user-start --config ~/.jtagd.conf      (once, if not already running)
   dtekv-run main.bin  upload and start           (or: make run)
   make clean          remove build output
   make BENCH=1 ...    benchmark builds for the performance report (section 9)


3. TRY IT IN THE WEB EMULATOR (no board needed)
   The game can be tested in the DTEK-V emulator at https://dtekv.fritiof.dev
   make EMU=1          build main.bin for the emulator
   Then open the emulator in a browser, load main.bin and use its switches
   and KEY1 button as described in section 4.
   The emulator cannot read the hardware performance counters, so the EMU=1
   build turns them off (SW9 then prints only zeros). A normal build
   (without EMU=1) uses the counters and does not run in the emulator.


4. CONTROLS
   SW0 on   walk right               SW1 on   walk left
   SW2 on   run (faster)             SW8 on   pause (the level clock stops too)
   KEY1     jump (hold for a higher jump) / start the game on the title screen
   SW9 on   print the hardware performance counters on the terminal every 5 s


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


6. PC SIMULATOR (optional, Linux only, e.g. the course VM)
   Runs the same game code on a PC and saves frames as images.
   make sim
   ./sim 600 R10-500 S10-500 J40 J90
       600 frames; hold right (R) and run (S) during frames 10-500;
       press jump (J) at frames 40 and 90. Every 10th frame is written to
       sim_out/ as a .ppm image.


7. CHANGING ART AND LEVELS
   Sprites  edit assets/sprites.txt (ASCII art + palette), then run
            make assets   (regenerates src/sprites_data.c and assets/preview.png)
            or convert a PNG:  python3 tools/png2c.py hero.png spr_hero
   Font     edit the glyphs in tools/gen_font.py, then run
            python3 tools/gen_font.py   (regenerates src/font.c, include/font.h)
   Levels   edit the strings in src/levels.c (15 rows, one character per tile;
            the legend is in include/level.h). Add a level with one line in
            g_levels[] at the bottom of src/levels.c.


8. SOURCE FILES
   src/main.c         start-up, 60 Hz frame loop, performance measurement,
                      the benchmark report (BENCH=1)
   src/game.c         game states (title, playing, dying, level clear, game
                      over), rules, pause, high score, camera, screen text
   src/player.c       hero movement, jumping, animation
   src/enemy.c        enemy movement and behaviour
   src/physics.c      tile collision, shared by the player and the enemies
   src/level.c        tile map: loading, queries, drawing
   src/levels.c       the three level layouts
   src/vga.c          double-buffered VGA drawing: tiles, sprites, text
                      (BYTECLEAR=1: byte-store experiment)
   src/timer.c        interval timer interrupt (60 Hz): paces the frame loop
                      and the level clock
   src/irq.c          interrupt dispatch (called from boot.S)
   src/interrupts.S   enable_interrupt (mie + mstatus)
   src/input.c        switches and KEY1 with edge detection; the scripted
                      benchmark input (BENCH=1)
   src/hud.c          7-segment displays and LEDs
   src/perf.c         RISC-V hardware performance counters (CSRs), report
                      and CSV printing, render-part profiling (BENCH=1)
   src/util.c         memset/memcpy (needed with -nostdlib), random numbers
   src/font.c, src/sprites_data.c   generated data (tools/gen_font.py,
                                    tools/sprites2c.py)
   include/           headers (hw.h holds every hardware address)
   tools/             sprite/font converters and the PC simulator
   boot.S, dtekv-lib.c/.h, dtekv-script.lds, softfloat.a   course files


9. PERFORMANCE ANALYSIS (BENCHMARK BUILDS, board only)
   A benchmark build ignores the switches and plays the same scripted run
   every time (start at frame 30, then run right and jump every 45 frames),
   so every build variant is measured on exactly the same 600 frames.
   After 600 frames (10 s) it prints one report on the terminal and stops:
   update, render, total, the render parts (clear sky, tiles, sprites,
   text + HUD), and one CSV line per measurement for a spreadsheet:
     CSV,label,frames,cycles,instret,mem,imiss,dmiss,istall,dstall,hazard,alu

   make BENCH=1                       -O3
   make BENCH=1 OPT=-O0               no optimisation
   make BENCH=1 BYTECLEAR=1           -O3, screen cleared with byte stores
   make BENCH=1 OPT=-O0 BYTECLEAR=1   -O0, byte stores
   then: dtekv-run main.bin, and copy the terminal output.

   IPC = instructions / cycles (printed x1000). The frame budget is
   30 000 000 / 60 = 500 000 cycles. Counters only work on the board:
   do not combine BENCH=1 with EMU=1 (all values would be 0).
