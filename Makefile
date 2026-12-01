
CC = gcc
CFLAGS = -std=gnu11 -g -O0 -Wall -Wextra -Wpedantic -Wno-main
OBJ = src/cpu.o

.PHONY: all clean

all: bin/cpu vasm/asm

bin/cpu: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)
src/cpu.o: src/cpu.c include/cpu.h
	$(CC) $(CFLAGS) -c $< -o $@
vasm/asm: vasm/vassembler.c vasm/vassembler.h include/cpu.h
	$(CC) $(CFLAGS) -Iinclude -Ivasm vasm/vassembler.c -o $@

clean:
	rm -f bin/cpu $(OBJ) vasm/asm bin/program bin/program.hex
