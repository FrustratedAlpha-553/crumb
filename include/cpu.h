#ifndef CPU_H
#define CPU_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

typedef uint32_t u32;
typedef uint16_t u16;
typedef int16_t  i16;

typedef uint8_t u8;
typedef int8_t  i8;

typedef struct cpu_t cpu_t;
typedef struct reg_t reg_t;
typedef struct ins_t ins_t;
typedef struct bus_t bus_t;

#ifndef CRUMB
#define CRUMB static inline
#endif 

typedef enum {
  T0,
  T1,
  T2,
  T3
} sc_t;

typedef enum {
  ZF = 0,
  CF,
  SF,
  OF
} flgs_t;

typedef enum {
  SYS_WRITE = 0,
  SYS_INVALID
} sys_t;

#define GP_REGS_CAP 0x8
#define MEMORY_SIZE 0x10000
#define PROGRAM_START_POINT 0x1000

#define cpu_unknown_opcode(op) \
    do { \
        fprintf(stderr, "Unknown opcode: 0x%x\n", op); \
        exit(42); \
    } while (0)

struct ins_t {
  const u8 opcode;
  const char *cmd;
};

struct reg_t {
	
	u16 value;
	bool used;
	const char *name;
	char *addr;
};

struct cpu_t {
  sc_t SC;
  reg_t R[GP_REGS_CAP];
  u16 AR,DR,IR,PC,SP;
  u8  FLGS;
};

struct bus_t {
  u16 addr_t;
  u16 data_t;
  struct {
    void (*read) (bus_t *);
    void (*write) (bus_t *);
  } control_t;
};

extern u8 memory[MEMORY_SIZE];
extern ins_t instruction[0x20];
extern cpu_t cpu;

#endif
