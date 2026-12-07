# Makefile - DTEK-V platformer
#
# The course files boot.S, dtekv-lib.c, dtekv-lib.h, dtekv-script.lds and
# softfloat.a (from the course's Lab 3) are in this folder.
#
#   make            build main.bin with -O3
#   make OPT=-O0    build without optimisation (performance analysis)
#   make EMU=1      build main.bin for the web emulator (dtekv.fritiof.dev)
#   make BENCH=1    benchmark build: scripted 600-frame run + one report
#                   (add OPT=-O0 and/or BYTECLEAR=1 for the other variants)
#   make VGATEST=1  VGA hardware check: colour bars, no game
#   make run        build + upload to the board (start jtagd first)
#   make assets     regenerate sprite C code from assets/sprites.txt
#   make sim        build the Linux PC simulator (see tools/sim/sim_main.c)
#
# Based on the course Makefile.

# Cross-compiler prefix: riscv32-unknown-elf-gcc, -ld, -objcopy, ...
# "?=" sets a default that the command line / environment can override.
TOOLCHAIN ?= riscv32-unknown-elf-
OPT       ?= -O3
# Compiler flags:
#   -Wall               all common warnings
#   -nostdlib           no C library, no start-up files (boot.S is ours)
#   $(OPT)              optimisation level (-O3 by default)
#   -mabi=ilp32         int, long and pointers are 32 bits; no float registers
#   -march=rv32imzicsr  instruction set: RV32 I (base integer) + M (multiply/
#                       divide) + Zicsr (csrr/csrw, needed for interrupts and
#                       the performance counters). No F: floats are emulated
#   -fno-builtin        do not treat memset, printf ... as built-in functions
#   -ffreestanding      no hosted environment: main is not special, no libc
#   -Iinclude           look for #include "..." files in include/
CFLAGS    := -Wall -nostdlib $(OPT) -mabi=ilp32 -march=rv32imzicsr \
             -fno-builtin -ffreestanding -Iinclude
# make EMU=1 : build for the web emulator (dtekv.fritiof.dev). It cannot
# read the performance-counter CSRs, so perf.c turns them off (see -DEMU).
# Double buffering stays on: the emulator only redraws its screen on a swap.
ifdef EMU
CFLAGS += -DEMU
endif
# make BENCH=1 : performance-analysis build. Plays a fixed, scripted
# 600-frame run (no switches needed), then prints one report: update,
# render, the render parts, and CSV lines for a spreadsheet.
#   make BENCH=1            (-O3)      make BENCH=1 OPT=-O0
#   make BENCH=1 BYTECLEAR=1           (byte-store experiment)
ifdef BENCH
CFLAGS += -DBENCH -DBUILD_OPT='"$(OPT)"'
endif
ifdef BYTECLEAR
CFLAGS += -DVGA_BYTE_CLEAR
endif
# make VGATEST=1 : draw colour bars in both frame buffers and print the
# VGA controller registers, then stop (checks monitor/adapter/cable).
ifdef VGATEST
CFLAGS += -DVGATEST
endif
LINKER    := dtekv-script.lds

# All source files: the course files + every .c and .S in src/.
SOURCES := boot.S dtekv-lib.c $(wildcard src/*.c) $(wildcard src/*.S)
# Their object file names: src/game.c -> game.o (gcc -c writes the .o
# into the current folder, without the src/ part).
OBJECTS := $(addsuffix .o, $(basename $(notdir $(SOURCES))))

# Targets that are not files, so make always runs them.
.PHONY: build clean run assets sim

# Default target. Always cleans first: there are no header dependencies,
# so a full rebuild is the simple way to never run stale code.
build: clean main.bin

# Compile everything, then link with the course linker script. boot.o is
# filtered out because the linker script already adds it (STARTUP(boot.o))
# at address 0. softfloat.a provides software floating point, in case any
# code uses float.
main.elf:
	$(TOOLCHAIN)gcc -c $(CFLAGS) $(SOURCES)
	$(TOOLCHAIN)ld -o $@ -T $(LINKER) $(filter-out boot.o, $(OBJECTS)) softfloat.a

# main.bin: the raw memory image that dtekv-run uploads. Also write a
# disassembly (main.elf.txt) for debugging and print the section sizes.
# ($< = the first prerequisite, $@ = the target.)
main.bin: main.elf
	$(TOOLCHAIN)objcopy --output-target binary $< $@
	$(TOOLCHAIN)objdump -D $< > $<.txt
	$(TOOLCHAIN)size $<

run: build
	dtekv-run main.bin

assets:
	python3 tools/sprites2c.py --preview

clean:
	rm -f *.o *.elf *.bin *.elf.txt sim

# ---- PC simulator (Linux, e.g. the course VM): see tools/sim/sim_main.c ----
# Same game sources, minus the files that only make sense on the board:
#   main.c   (the simulator has its own main)
#   perf.c   (RISC-V CSR instructions)
#   irq.c, timer.c (no interrupts on the PC; sim_main.c provides g_ticks)
#   util.c   (the PC's C library already has memset / memcpy)
# Built with the PC's own gcc: -O1 -g for quick builds that debug well.
SIM_SRC := tools/sim/sim_main.c $(filter-out src/main.c src/perf.c src/irq.c src/timer.c src/util.c, $(wildcard src/*.c))
sim: $(SIM_SRC)
	gcc -O1 -g -Wall -Iinclude -o sim $(SIM_SRC)
