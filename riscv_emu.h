#ifndef RISCV_EMU_H
#define RISCV_EMU_H

#include <stdint.h>
#include <stdbool.h>

#define MEMORY_SIZE (64 * 1024 * 1024)  // 64MB de memória
#define NUM_REGS 32

// Estrutura da CPU RISC-V
typedef struct {
    uint32_t regs[NUM_REGS];  // Registradores x0-x31
    uint32_t pc;               // Program Counter
    uint8_t *memory;           // Memória
    bool running;              // Estado de execução
} RiscvCpu;

// Opcodes RV32I
#define OPCODE_LUI      0x37
#define OPCODE_AUIPC    0x17
#define OPCODE_JAL      0x6F
#define OPCODE_JALR     0x67
#define OPCODE_BRANCH   0x63
#define OPCODE_LOAD     0x03
#define OPCODE_STORE    0x23
#define OPCODE_IMM      0x13
#define OPCODE_OP       0x33
#define OPCODE_FENCE    0x0F
#define OPCODE_SYSTEM   0x73

// Funções de branch (funct3)
#define FUNCT3_BEQ  0x0
#define FUNCT3_BNE  0x1
#define FUNCT3_BLT  0x4
#define FUNCT3_BGE  0x5
#define FUNCT3_BLTU 0x6
#define FUNCT3_BGEU 0x7

// Funções de load (funct3)
#define FUNCT3_LB  0x0
#define FUNCT3_LH  0x1
#define FUNCT3_LW  0x2
#define FUNCT3_LBU 0x4
#define FUNCT3_LHU 0x5

// Funções de store (funct3)
#define FUNCT3_SB 0x0
#define FUNCT3_SH 0x1
#define FUNCT3_SW 0x2

// Funções de operações imediatas (funct3)
#define FUNCT3_ADDI  0x0
#define FUNCT3_SLTI  0x2
#define FUNCT3_SLTIU 0x3
#define FUNCT3_XORI  0x4
#define FUNCT3_ORI   0x6
#define FUNCT3_ANDI  0x7
#define FUNCT3_SLLI  0x1
#define FUNCT3_SRLI_SRAI 0x5

// Funções de operações registrador-registrador (funct3)
#define FUNCT3_ADD_SUB 0x0
#define FUNCT3_SLL     0x1
#define FUNCT3_SLT     0x2
#define FUNCT3_SLTU    0x3
#define FUNCT3_XOR     0x4
#define FUNCT3_SRL_SRA 0x5
#define FUNCT3_OR      0x6
#define FUNCT3_AND     0x7

// Funções da API
RiscvCpu* cpu_create(void);
void cpu_destroy(RiscvCpu *cpu);
void cpu_reset(RiscvCpu *cpu);
bool cpu_load_program(RiscvCpu *cpu, const uint8_t *program, size_t size, uint32_t addr);
void cpu_step(RiscvCpu *cpu);
void cpu_run(RiscvCpu *cpu);
void cpu_dump_state(RiscvCpu *cpu);

// Funções de memória
uint8_t mem_read8(RiscvCpu *cpu, uint32_t addr);
uint16_t mem_read16(RiscvCpu *cpu, uint32_t addr);
uint32_t mem_read32(RiscvCpu *cpu, uint32_t addr);
void mem_write8(RiscvCpu *cpu, uint32_t addr, uint8_t value);
void mem_write16(RiscvCpu *cpu, uint32_t addr, uint16_t value);
void mem_write32(RiscvCpu *cpu, uint32_t addr, uint32_t value);

#endif // RISCV_EMU_H
