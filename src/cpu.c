

#include "../include/cpu.h"
#include <stdio.h>
#include <sys/mman.h>

u8 memory[MEMORY_SIZE] = {0};

static u8 opcode = 0;
static u8 dreg = 0;
static u8 mode = 0;
static u8 val = 0;

enum {
  NOP,MOV,LDR,LD,
  ST,PUSH,POP,ADD,
  SUB,MUL,DIV,INC,
  DEC,AND,OR,XOR,
  NOT,SHL,SHR,CMP,
  JMP,JZ,JNZ,JB,
  JNB,JL,JNL,JG,
  CALL,RET,SYS,HLT
};

enum {
  CRUMB_BINARY_INSTRUCTION = 0,
  CRUMB_REGISTER_UNARY_INSTRUCTION,
  CRUMB_JUMP_INSTRUCTION,
  CRUMB_NO_OPERAND_INSTRUCTION,
  CRUMB_INVALID_INSTRUCTION,
};

ins_t instruction[0x20] = {
    {0x00, "nop"},
    {0x01, "mov"},
    {0x02, "ldr"},
    {0x03, "ld"},
    {0x04, "st"},
    {0x05, "push"},
    {0x06, "pop"},
    {0x07, "add"},
    {0x08, "sub"},
    {0x09, "mul"},
    {0x0a, "div"},
    {0x0b, "inc"},
    {0x0c, "dec"},
    {0x0d, "and"},
    {0x0e, "or"},
    {0x0f, "xor"},
    {0x10, "not"},
    {0x11, "shl"},
    {0x12, "shr"},
    {0x13, "cmp"},
    {0x14, "jmp"},
    {0x15, "jz"},
    {0x16, "jnz"},
    {0x17, "jb"},
    {0x18, "jnb"},
    {0x19, "jl"},
    {0x1a, "jnl"},
    {0x1b, "jg"},
    {0x1c, "call"},
    {0x1d, "ret"},
    {0x1e, "syscall"},
    {0x1f, "hlt"},
};

cpu_t cpu = {
  .SC = T0,
  .R = {
	  {0, false, "r0",NULL},
	  {0, false, "r1",NULL},
	  {0, false, "r2",NULL},
	  {0, false, "r3",NULL},
	  {0, false, "r4",NULL},
	  {0, false, "r5",NULL},
	  {0, false, "r6",NULL},
	  {0, false, "r7",NULL}
  },
  .AR = 0,
  .DR = 0,
  .IR = 0,
  .PC = PROGRAM_START_POINT,
  .SP = MEMORY_SIZE - 2,
  .FLGS = 0
};


CRUMB void memory_error(u16 addr, const char *operation)
{
  fprintf(stderr, "memory error: %s at 0x%04X\n", operation, addr);
  exit(EXIT_FAILURE);
}

CRUMB u8 mem_read_8(u16 addr)
{
  return memory[addr];
}

CRUMB u16 mem_read_16(u16 addr)
{
  if (addr == UINT16_MAX)
    memory_error(addr, "16-bit read crosses address-space boundary");
  return (u16)(((u16)memory[addr] << 8) | memory[(u16)(addr + 1)]);
}

CRUMB u8 mem_write_8(u16 addr, u8 data)
{
  memory[addr] = data;
  return data;
}

CRUMB u16 mem_write_16(u16 addr, u16 data)
{
  if (addr == UINT16_MAX)
    memory_error(addr, "16-bit write crosses address-space boundary");
  memory[addr] = (u8)((data >> 8) & 0xFF);
  memory[(u16)(addr + 1)] = (u8)(data & 0xFF);
  return data;
}

CRUMB void opcode_error(const char *message)
{
  fprintf(stderr, "CPU error: %s\n", message);
  exit(EXIT_FAILURE);
}

CRUMB void move(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in mov");
  cpu->R[ireg].value = operand;
}

CRUMB void load(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in load");
  cpu->AR = operand;
  cpu->R[ireg].value = mem_read_16(cpu->AR);
}

CRUMB void store(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in store");
  cpu->AR = operand;
  mem_write_16(cpu->AR, cpu->R[ireg].value);
}

CRUMB void push(cpu_t *cpu, u16 operand, u8 ireg)
{
  (void)operand;
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in push");
  if (cpu->SP < 2) opcode_error("stack overflow");
  cpu->SP -= 2;
  mem_write_16(cpu->SP, cpu->R[ireg].value);
}

CRUMB void pop(cpu_t *cpu, u16 operand, u8 ireg)
{
  (void)operand;
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in pop");
  if (cpu->SP > MEMORY_SIZE - 2) opcode_error("stack underflow");
  cpu->R[ireg].value = mem_read_16(cpu->SP);
  cpu->SP += 2;
}

CRUMB void add(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in add");
  cpu->R[ireg].value += operand;
}

CRUMB void sub(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in sub");
  cpu->R[ireg].value -= operand;
}

CRUMB void mul(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in mul");
  cpu->R[ireg].value *= operand;
}

CRUMB void divide(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in div");
  if (operand == 0) opcode_error("division by zero");
  cpu->R[ireg].value /= operand;
}

CRUMB void increase(cpu_t *cpu, u16 operand, u8 ireg)
{
  (void)operand;
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in inc");
  cpu->R[ireg].value += 1;
}

CRUMB void decrease(cpu_t *cpu, u16 operand, u8 ireg)
{
  (void)operand;
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in dec");
  cpu->R[ireg].value -= 1;
}

CRUMB void and(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in and");
  cpu->R[ireg].value &= operand;
}

CRUMB void or(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in or");
  cpu->R[ireg].value |= operand;
}

CRUMB void xor(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in xor");
  cpu->R[ireg].value ^= operand;
}

CRUMB void not(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in not");
  cpu->R[ireg].value = (u16)~operand;
}

CRUMB void shl(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in shl");
  if (operand >= 16) {
    cpu->R[ireg].value = 0;
    return;
  }
  cpu->R[ireg].value <<= operand;
}

CRUMB void shr(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in shr");
  if (operand >= 16) {
    cpu->R[ireg].value = 0;
    return;
  }
  cpu->R[ireg].value >>= operand;
}

CRUMB void compare(cpu_t *cpu, u16 operand, u8 ireg)
{
  if (!cpu || ireg >= GP_REGS_CAP) opcode_error("invalid register in cmp");

  u16 lhs = cpu->R[ireg].value;
  u16 rhs = operand;
  u16 result = (u16)(lhs - rhs);
  u8 flags = 0;

  if (result == 0)
    flags |= (u8)(1u << ZF);
  if (lhs < rhs)
    flags |= (u8)(1u << CF);
  if (result & 0x8000u)
    flags |= (u8)(1u << SF);
  if (((lhs ^ rhs) & 0x8000u) && ((lhs ^ result) & 0x8000u))
    flags |= (u8)(1u << OF);

  cpu->FLGS = flags;
}

CRUMB void halt(cpu_t *cpu, u16 operand, u8 ireg)
{
  (void)ireg;
  (void)operand;
  if (!cpu) opcode_error("null CPU in hlt");
  fprintf(stdout, "\n[CRUMB]:\n\t(%u)\n", cpu->R[0].value);
  exit(EXIT_SUCCESS);
}

CRUMB void mark_used(cpu_t *c, u8 reg)
{
  if (reg < GP_REGS_CAP)
    c->R[reg].used = true;
}

CRUMB u16 jump_address(u8 target)
{
  return (u16)(PROGRAM_START_POINT + ((u16)target * 2u));
}

CRUMB bool flag_is_set(const cpu_t *c, flgs_t flag)
{
  return (c->FLGS & (u8)(1u << flag)) != 0;
}

CRUMB void ExecuteInstruction(cpu_t *c,u16 *irls, u8 *op, u8 *dst,
                                        u8 *operand_bits, u8 operand_mode)
{
  if (!c || !op || !dst || !operand_bits)
    exit(EXIT_FAILURE);

  if (*dst >= GP_REGS_CAP)
    cpu_unknown_opcode(*op);

  u16 operand = operand_mode
      ? c->R[*operand_bits & 0x07].value
      : *operand_bits;

  switch (*op) {
  case NOP:
    break;

  case MOV:
    move(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case LDR:
  case LD:
    load(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case ST:
    store(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case PUSH:
    push(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case POP:
    pop(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case ADD:
    add(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case SUB:
    sub(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case MUL:
    mul(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case DIV:
    divide(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case INC:
    increase(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case DEC:
    decrease(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case AND:
    and(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case OR:
    or(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case XOR:
    xor(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case NOT:
    if (operand_mode) {
      fprintf(stderr, "CPU error: not expects an immediate operand\n");
      exit(EXIT_FAILURE);
    }
    not(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case SHL:
    shl(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case SHR:
    shr(c, operand, *dst);
    mark_used(c, *dst);
    break;

  case CMP:
    compare(c, operand, *dst);
    break;

  case JMP:
    c->PC = jump_address(*operand_bits);
    break;

  case JZ:
    if (flag_is_set(c, ZF))
      c->PC = jump_address(*operand_bits);
    break;

  case JNZ:
    if (!flag_is_set(c, ZF))
      c->PC = jump_address(*operand_bits);
    break;

  case JB:
    if (flag_is_set(c, CF))
      c->PC = jump_address(*operand_bits);
    break;

  case JNB:
    if (!flag_is_set(c, CF))
      c->PC = jump_address(*operand_bits);
    break;

  case JL:
    if (flag_is_set(c, SF) != flag_is_set(c, OF))
      c->PC = jump_address(*operand_bits);
    break;

  case JNL:
    if (flag_is_set(c, SF) == flag_is_set(c, OF))
      c->PC = jump_address(*operand_bits);
    break;

  case JG:
    if (!flag_is_set(c, ZF) &&
        (flag_is_set(c, SF) == flag_is_set(c, OF)))
      c->PC = jump_address(*operand_bits);
    break;

  case CALL: 
    if (c->SP < PROGRAM_START_POINT + 2)
      {
        fprintf(stderr, "CPU error: stack overflow\n");
        exit(EXIT_FAILURE);
      }
    c->SP -= 2;
    mem_write_16(c->SP, c->PC);
    c->PC = jump_address(*operand_bits);
    break;

  case RET:
    if (c->SP > MEMORY_SIZE - 4)
      {
        fprintf(stderr, "CPU error: stack underflow\n");
        exit(EXIT_FAILURE);
      }
    c->PC = mem_read_16(c->SP);
    c->SP += 2;
    break;

  case SYS:
    if (irls == NULL) {
		fprintf(stderr, "CPU error: lack of syscall args\n");
        exit(EXIT_FAILURE);
    }
    switch (c->R[0].value) {
    case 1:
		write(c->R[0].value, c->R[1].addr, c->R[2].value);
		break;
    default:
		fprintf(stderr, "CPU error: syscall is not implemented\n");        
		break;
    }
    break;
	
  case HLT:
    halt(c, operand, *dst);
    break;

  default:
    cpu_unknown_opcode(*op);
  }
}

CRUMB i8 FetchInstruction(cpu_t *c)
{
  if (c->PC > MEMORY_SIZE - 2)
    return -1;

  c->AR = c->PC;
  c->DR = mem_read_16(c->AR);
  c->IR = c->DR;
  c->PC = (u16)(c->PC + 2);
  return 0;
}

CRUMB void DecodeInstruction(cpu_t *c)
{
  opcode = (u8)((c->IR >> 11) & 0x1F);
  dreg = (u8)((c->IR >> 8) & 0x07);
  mode = (u8)((c->IR >> 7) & 0x01);
  val = (u8)(c->IR & 0x7F);
}

CRUMB bool is_no_operand_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "nop") == 0 ||
         strcmp(mnemonic, "ret") == 0 ||
         strcmp(mnemonic, "syscall") == 0 ||
         strcmp(mnemonic, "hlt") == 0;
}

CRUMB bool is_register_unary_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "push") == 0 ||
         strcmp(mnemonic, "pop") == 0 ||
         strcmp(mnemonic, "inc") == 0 ||
         strcmp(mnemonic, "dec") == 0;
}

CRUMB bool is_jump_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "jmp") == 0 ||
         strcmp(mnemonic, "jz") == 0 ||
         strcmp(mnemonic, "jnz") == 0 ||
         strcmp(mnemonic, "jb") == 0 ||
         strcmp(mnemonic, "jnb") == 0 ||
         strcmp(mnemonic, "jl") == 0 ||
         strcmp(mnemonic, "jnl") == 0 ||
         strcmp(mnemonic, "jg") == 0 ||
         strcmp(mnemonic, "call") == 0;
}

CRUMB bool is_binary_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "mov") == 0 ||
         strcmp(mnemonic, "ldr") == 0 ||
         strcmp(mnemonic, "ld") == 0 ||
         strcmp(mnemonic, "st") == 0 ||
         strcmp(mnemonic, "add") == 0 ||
         strcmp(mnemonic, "sub") == 0 ||
         strcmp(mnemonic, "mul") == 0 ||
         strcmp(mnemonic, "div") == 0 ||
         strcmp(mnemonic, "and") == 0 ||
         strcmp(mnemonic, "or") == 0 ||
         strcmp(mnemonic, "xor") == 0 ||
         strcmp(mnemonic, "not") == 0 ||
         strcmp(mnemonic, "shl") == 0 ||
         strcmp(mnemonic, "shr") == 0 ||
         strcmp(mnemonic, "cmp") == 0;
}

CRUMB u8 set_instruction(const char *mnemonic)
{
  if (is_binary_instruction(mnemonic))
    return CRUMB_BINARY_INSTRUCTION;
  if (is_register_unary_instruction(mnemonic))
    return CRUMB_REGISTER_UNARY_INSTRUCTION;
  if (is_jump_instruction(mnemonic))
    return CRUMB_JUMP_INSTRUCTION;
  if (is_no_operand_instruction(mnemonic))
    return CRUMB_NO_OPERAND_INSTRUCTION;
  return CRUMB_INVALID_INSTRUCTION;
}

CRUMB void DumpInstruction()
{
  if (opcode >= 0x20)
    cpu_unknown_opcode(opcode);
  switch (set_instruction(instruction[opcode].cmd)) {
  case CRUMB_BINARY_INSTRUCTION:
	  if (mode) {
		  fprintf(stdout, "0x%04X\t\t%s\t%s, %s\n",cpu.PC, instruction[opcode].cmd, cpu.R[dreg].name,
				  cpu.R[val].name);
		  break;
	  }
	  fprintf(stdout, "0x%04X\t\t%s\t%s, $%u\n",cpu.PC, instruction[opcode].cmd, cpu.R[dreg].name,val);
      break;
		  
  case CRUMB_REGISTER_UNARY_INSTRUCTION:
	  fprintf(stdout, "0x%04X\t\t%s\t%s\n",cpu.PC, instruction[opcode].cmd, cpu.R[dreg].name);
	  break;

  case CRUMB_JUMP_INSTRUCTION:
	  fprintf(stdout, "0x%04X\t\t%s\t<0x%04X>\n",cpu.PC, instruction[opcode].cmd, (u16) ((val * 2U) + (PROGRAM_START_POINT + 2U)));
	  break;
  case CRUMB_NO_OPERAND_INSTRUCTION:
	  fprintf(stdout, "0x%04X\t\t%s\n",cpu.PC, instruction[opcode].cmd);
	  break;
  default:
	  fprintf(stderr, "Invalid\n");
	  break;
  }
}

CRUMB i8 load_f2mem(const char *filename)
{
  FILE *fp = fopen(filename, "rb");
  if (!fp) return -1;

  memset(memory, 0, sizeof(memory));

  size_t max_program_size = MEMORY_SIZE - PROGRAM_START_POINT;
  size_t n = fread(memory + PROGRAM_START_POINT, 1, max_program_size, fp);
  if (ferror(fp)) {
    fclose(fp);
    return -1;
  }

  if (!feof(fp)) {
    fprintf(stderr, "CPU error: program is larger than available memory\n");
    fclose(fp);
    return -1;
  }

  fclose(fp);
  return n > 0 ? 0 : 0;
}

u16 main(int argc, char **argv) {
	
	if (argc !=  2) {
		fprintf(stderr, "Usage: %s <file-name>\n", argv[0]);
		return EXIT_FAILURE;
	}

	if ((load_f2mem(argv[1]) < 0)) {
		fprintf(stderr, "CPU error: cannot load program '%s'\n", argv[1]);
		return EXIT_FAILURE;
	}
	
	u8 i = 0,magic = 4;
	u16 *ThreeTopIR = (u16 *)malloc(magic * sizeof(u16));
	assert(ThreeTopIR != NULL);
  
	
	while (true) {
		switch (cpu.SC) {
		case T0:
			if (FetchInstruction(&cpu) < 0) {
				fprintf(stderr, "CPU error: PC 0x%04X is outside executable memory\n", cpu.PC);
				return EXIT_FAILURE;
			}
			if (magic > 0) {
				
				ThreeTopIR[i] = cpu.IR;
				magic--;
				i++;
			} else {
				
				magic = 4;
				i = 0;
	  
				free(ThreeTopIR);
				
				ThreeTopIR = (u16 *)malloc(magic * sizeof(u16));
			}
			
			cpu.SC = T1;
			break;
			
		case T1:
			DecodeInstruction(&cpu);
			cpu.SC = T2;
			break;
			
		case T2:
			DumpInstruction();
			ExecuteInstruction(&cpu,ThreeTopIR, &opcode, &dreg, &val, mode);
			cpu.SC = T0;
			break;
			
		default:
			fprintf(stderr, "CPU error: invalid state %d\n", cpu.SC);
			return EXIT_FAILURE;
	  }
	}
	free(ThreeTopIR);
	return 0;
}
