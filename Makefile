# Makefile - DTEK-V platformer (based on the course Makefile)
#
#   make            build main.bin (-O3)
#   make OPT=-O0    build without optimisation
#   make VGATEST=1  VGA hardware check: colour bars, no game
#   make run        build + upload to the board (start jtagd first)
#   make assets     regenerate sprite C code from assets/sprites.txt

TOOLCHAIN ?= riscv32-unknown-elf-
OPT       ?= -O3
# Zicsr for the CSR instructions used by interrupts; no F, floats come from softfloat.a
CFLAGS    := -Wall -nostdlib $(OPT) -mabi=ilp32 -march=rv32imzicsr \
             -fno-builtin -ffreestanding -Iinclude
ifdef VGATEST
CFLAGS += -DVGATEST
endif
LINKER    := dtekv-script.lds

SOURCES := boot.S dtekv-lib.c $(wildcard src/*.c) $(wildcard src/*.S)
# gcc -c writes objects to the current folder: src/game.c -> game.o
OBJECTS := $(addsuffix .o, $(basename $(notdir $(SOURCES))))

.PHONY: build clean run assets

# always rebuild: there is no header dependency tracking
build: clean main.bin

# boot.o is left out: the linker script adds it via STARTUP(boot.o)
main.elf:
	$(TOOLCHAIN)gcc -c $(CFLAGS) $(SOURCES)
	$(TOOLCHAIN)ld -o $@ -T $(LINKER) $(filter-out boot.o, $(OBJECTS)) softfloat.a

# raw image for dtekv-run, plus a disassembly in main.elf.txt
main.bin: main.elf
	$(TOOLCHAIN)objcopy --output-target binary $< $@
	$(TOOLCHAIN)objdump -D $< > $<.txt
	$(TOOLCHAIN)size $<

run: build
	dtekv-run main.bin

assets:
	python3 tools/sprites2c.py --preview

clean:
	rm -f *.o *.elf *.bin *.elf.txt
