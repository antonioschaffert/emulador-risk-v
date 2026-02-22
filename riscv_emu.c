#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "riscv_emu.h"

// Nomes dos registradores para debug
static const char *reg_names[32] = {
    "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
    "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
    "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7",
    "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"
};

// Extensão de sinal
static inline int32_t sign_extend(uint32_t value, int bits) {
    int32_t sign_bit = 1 << (bits - 1);
    return (int32_t)((value ^ sign_bit) - sign_bit);
}

// Extração de campos da instrução
static inline uint32_t get_opcode(uint32_t inst) { return inst & 0x7F; }
static inline uint32_t get_rd(uint32_t inst) { return (inst >> 7) & 0x1F; }
static inline uint32_t get_funct3(uint32_t inst) { return (inst >> 12) & 0x7; }
static inline uint32_t get_rs1(uint32_t inst) { return (inst >> 15) & 0x1F; }
static inline uint32_t get_rs2(uint32_t inst) { return (inst >> 20) & 0x1F; }
static inline uint32_t get_funct7(uint32_t inst) { return (inst >> 25) & 0x7F; }

// Imediatos
static inline int32_t get_imm_i(uint32_t inst) {
    return sign_extend(inst >> 20, 12);
}

static inline int32_t get_imm_s(uint32_t inst) {
    uint32_t imm = ((inst >> 7) & 0x1F) | ((inst >> 20) & 0xFE0);
    return sign_extend(imm, 12);
}

static inline int32_t get_imm_b(uint32_t inst) {
    uint32_t imm = ((inst >> 7) & 0x1E) | ((inst >> 20) & 0x7E0) |
                   ((inst << 4) & 0x800) | ((inst >> 19) & 0x1000);
    return sign_extend(imm, 13);
}

static inline int32_t get_imm_u(uint32_t inst) {
    return (int32_t)(inst & 0xFFFFF000);
}

static inline int32_t get_imm_j(uint32_t inst) {
    uint32_t imm = ((inst >> 20) & 0x7FE) | ((inst >> 9) & 0x800) |
                   (inst & 0xFF000) | ((inst >> 11) & 0x100000);
    return sign_extend(imm, 21);
}

// Funções de memória
uint8_t mem_read8(RiscvCpu *cpu, uint32_t addr) {
    if (addr >= MEMORY_SIZE) {
        fprintf(stderr, "Erro: leitura fora dos limites da memória: 0x%08X\n", addr);
        cpu->running = false;
        return 0;
    }
    return cpu->memory[addr];
}

uint16_t mem_read16(RiscvCpu *cpu, uint32_t addr) {
    return mem_read8(cpu, addr) | ((uint16_t)mem_read8(cpu, addr + 1) << 8);
}

uint32_t mem_read32(RiscvCpu *cpu, uint32_t addr) {
    return mem_read8(cpu, addr) |
           ((uint32_t)mem_read8(cpu, addr + 1) << 8) |
           ((uint32_t)mem_read8(cpu, addr + 2) << 16) |
           ((uint32_t)mem_read8(cpu, addr + 3) << 24);
}

void mem_write8(RiscvCpu *cpu, uint32_t addr, uint8_t value) {
    if (addr >= MEMORY_SIZE) {
        fprintf(stderr, "Erro: escrita fora dos limites da memória: 0x%08X\n", addr);
        cpu->running = false;
        return;
    }
    cpu->memory[addr] = value;
}

void mem_write16(RiscvCpu *cpu, uint32_t addr, uint16_t value) {
    mem_write8(cpu, addr, value & 0xFF);
    mem_write8(cpu, addr + 1, (value >> 8) & 0xFF);
}

void mem_write32(RiscvCpu *cpu, uint32_t addr, uint32_t value) {
    mem_write8(cpu, addr, value & 0xFF);
    mem_write8(cpu, addr + 1, (value >> 8) & 0xFF);
    mem_write8(cpu, addr + 2, (value >> 16) & 0xFF);
    mem_write8(cpu, addr + 3, (value >> 24) & 0xFF);
}

// Criação e destruição da CPU
RiscvCpu* cpu_create(void) {
    RiscvCpu *cpu = (RiscvCpu*)malloc(sizeof(RiscvCpu));
    if (!cpu) return NULL;

    cpu->memory = (uint8_t*)calloc(MEMORY_SIZE, 1);
    if (!cpu->memory) {
        free(cpu);
        return NULL;
    }

    cpu_reset(cpu);
    return cpu;
}

void cpu_destroy(RiscvCpu *cpu) {
    if (cpu) {
        free(cpu->memory);
        free(cpu);
    }
}

void cpu_reset(RiscvCpu *cpu) {
    memset(cpu->regs, 0, sizeof(cpu->regs));
    cpu->pc = 0;
    cpu->running = true;
}

bool cpu_load_program(RiscvCpu *cpu, const uint8_t *program, size_t size, uint32_t addr) {
    if (addr + size > MEMORY_SIZE) {
        fprintf(stderr, "Erro: programa muito grande para a memória\n");
        return false;
    }
    memcpy(&cpu->memory[addr], program, size);
    cpu->pc = addr;
    return true;
}

// Execução de instruções
static void exec_lui(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    int32_t imm = get_imm_u(inst);
    if (rd != 0) cpu->regs[rd] = imm;
}

static void exec_auipc(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    int32_t imm = get_imm_u(inst);
    if (rd != 0) cpu->regs[rd] = cpu->pc + imm;
}

static void exec_jal(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    int32_t imm = get_imm_j(inst);
    if (rd != 0) cpu->regs[rd] = cpu->pc + 4;
    cpu->pc = cpu->pc + imm - 4;  // -4 porque pc será incrementado depois
}

static void exec_jalr(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    uint32_t rs1 = get_rs1(inst);
    int32_t imm = get_imm_i(inst);
    uint32_t target = (cpu->regs[rs1] + imm) & ~1;
    if (rd != 0) cpu->regs[rd] = cpu->pc + 4;
    cpu->pc = target - 4;
}

static void exec_branch(RiscvCpu *cpu, uint32_t inst) {
    uint32_t funct3 = get_funct3(inst);
    uint32_t rs1 = get_rs1(inst);
    uint32_t rs2 = get_rs2(inst);
    int32_t imm = get_imm_b(inst);

    int32_t a = (int32_t)cpu->regs[rs1];
    int32_t b = (int32_t)cpu->regs[rs2];
    uint32_t ua = cpu->regs[rs1];
    uint32_t ub = cpu->regs[rs2];

    bool taken = false;
    switch (funct3) {
        case FUNCT3_BEQ:  taken = (a == b); break;
        case FUNCT3_BNE:  taken = (a != b); break;
        case FUNCT3_BLT:  taken = (a < b); break;
        case FUNCT3_BGE:  taken = (a >= b); break;
        case FUNCT3_BLTU: taken = (ua < ub); break;
        case FUNCT3_BGEU: taken = (ua >= ub); break;
        default:
            fprintf(stderr, "Branch funct3 inválido: %d\n", funct3);
    }

    if (taken) {
        cpu->pc = cpu->pc + imm - 4;
    }
}

static void exec_load(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    uint32_t rs1 = get_rs1(inst);
    uint32_t funct3 = get_funct3(inst);
    int32_t imm = get_imm_i(inst);
    uint32_t addr = cpu->regs[rs1] + imm;

    uint32_t value = 0;
    switch (funct3) {
        case FUNCT3_LB:
            value = sign_extend(mem_read8(cpu, addr), 8);
            break;
        case FUNCT3_LH:
            value = sign_extend(mem_read16(cpu, addr), 16);
            break;
        case FUNCT3_LW:
            value = mem_read32(cpu, addr);
            break;
        case FUNCT3_LBU:
            value = mem_read8(cpu, addr);
            break;
        case FUNCT3_LHU:
            value = mem_read16(cpu, addr);
            break;
        default:
            fprintf(stderr, "Load funct3 inválido: %d\n", funct3);
    }

    if (rd != 0) cpu->regs[rd] = value;
}

static void exec_store(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rs1 = get_rs1(inst);
    uint32_t rs2 = get_rs2(inst);
    uint32_t funct3 = get_funct3(inst);
    int32_t imm = get_imm_s(inst);
    uint32_t addr = cpu->regs[rs1] + imm;
    uint32_t value = cpu->regs[rs2];

    switch (funct3) {
        case FUNCT3_SB:
            mem_write8(cpu, addr, value & 0xFF);
            break;
        case FUNCT3_SH:
            mem_write16(cpu, addr, value & 0xFFFF);
            break;
        case FUNCT3_SW:
            mem_write32(cpu, addr, value);
            break;
        default:
            fprintf(stderr, "Store funct3 inválido: %d\n", funct3);
    }
}

static void exec_imm(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    uint32_t rs1 = get_rs1(inst);
    uint32_t funct3 = get_funct3(inst);
    int32_t imm = get_imm_i(inst);
    uint32_t shamt = imm & 0x1F;

    int32_t a = (int32_t)cpu->regs[rs1];
    uint32_t ua = cpu->regs[rs1];
    uint32_t result = 0;

    switch (funct3) {
        case FUNCT3_ADDI:
            result = a + imm;
            break;
        case FUNCT3_SLTI:
            result = (a < imm) ? 1 : 0;
            break;
        case FUNCT3_SLTIU:
            result = (ua < (uint32_t)imm) ? 1 : 0;
            break;
        case FUNCT3_XORI:
            result = ua ^ imm;
            break;
        case FUNCT3_ORI:
            result = ua | imm;
            break;
        case FUNCT3_ANDI:
            result = ua & imm;
            break;
        case FUNCT3_SLLI:
            result = ua << shamt;
            break;
        case FUNCT3_SRLI_SRAI:
            if (imm & 0x400) {
                // SRAI
                result = (int32_t)a >> shamt;
            } else {
                // SRLI
                result = ua >> shamt;
            }
            break;
    }

    if (rd != 0) cpu->regs[rd] = result;
}

static void exec_op(RiscvCpu *cpu, uint32_t inst) {
    uint32_t rd = get_rd(inst);
    uint32_t rs1 = get_rs1(inst);
    uint32_t rs2 = get_rs2(inst);
    uint32_t funct3 = get_funct3(inst);
    uint32_t funct7 = get_funct7(inst);

    int32_t a = (int32_t)cpu->regs[rs1];
    int32_t b = (int32_t)cpu->regs[rs2];
    uint32_t ua = cpu->regs[rs1];
    uint32_t ub = cpu->regs[rs2];
    uint32_t result = 0;

    switch (funct3) {
        case FUNCT3_ADD_SUB:
            if (funct7 == 0x20) {
                result = a - b;  // SUB
            } else {
                result = a + b;  // ADD
            }
            break;
        case FUNCT3_SLL:
            result = ua << (ub & 0x1F);
            break;
        case FUNCT3_SLT:
            result = (a < b) ? 1 : 0;
            break;
        case FUNCT3_SLTU:
            result = (ua < ub) ? 1 : 0;
            break;
        case FUNCT3_XOR:
            result = ua ^ ub;
            break;
        case FUNCT3_SRL_SRA:
            if (funct7 == 0x20) {
                result = a >> (ub & 0x1F);  // SRA
            } else {
                result = ua >> (ub & 0x1F);  // SRL
            }
            break;
        case FUNCT3_OR:
            result = ua | ub;
            break;
        case FUNCT3_AND:
            result = ua & ub;
            break;
    }

    if (rd != 0) cpu->regs[rd] = result;
}

static void exec_system(RiscvCpu *cpu, uint32_t inst) {
    uint32_t funct12 = inst >> 20;

    if (funct12 == 0x000) {
        // ECALL - chamada de sistema
        uint32_t syscall = cpu->regs[17];  // a7
        switch (syscall) {
            case 1:  // print_int
                printf("%d", (int32_t)cpu->regs[10]);
                break;
            case 4:  // print_string
                {
                    uint32_t addr = cpu->regs[10];
                    char c;
                    while ((c = mem_read8(cpu, addr++)) != 0) {
                        putchar(c);
                    }
                }
                break;
            case 10: // exit
                cpu->running = false;
                break;
            case 11: // print_char
                putchar(cpu->regs[10] & 0xFF);
                break;
            case 93: // exit (Linux)
                cpu->running = false;
                break;
            default:
                printf("[ECALL: a7=%d, a0=%d]\n", syscall, cpu->regs[10]);
        }
    } else if (funct12 == 0x001) {
        // EBREAK
        printf("[EBREAK at PC=0x%08X]\n", cpu->pc);
        cpu->running = false;
    }
}

void cpu_step(RiscvCpu *cpu) {
    if (!cpu->running) return;

    uint32_t inst = mem_read32(cpu, cpu->pc);
    uint32_t opcode = get_opcode(inst);

    switch (opcode) {
        case OPCODE_LUI:
            exec_lui(cpu, inst);
            break;
        case OPCODE_AUIPC:
            exec_auipc(cpu, inst);
            break;
        case OPCODE_JAL:
            exec_jal(cpu, inst);
            break;
        case OPCODE_JALR:
            exec_jalr(cpu, inst);
            break;
        case OPCODE_BRANCH:
            exec_branch(cpu, inst);
            break;
        case OPCODE_LOAD:
            exec_load(cpu, inst);
            break;
        case OPCODE_STORE:
            exec_store(cpu, inst);
            break;
        case OPCODE_IMM:
            exec_imm(cpu, inst);
            break;
        case OPCODE_OP:
            exec_op(cpu, inst);
            break;
        case OPCODE_FENCE:
            // FENCE - no-op neste emulador simples
            break;
        case OPCODE_SYSTEM:
            exec_system(cpu, inst);
            break;
        default:
            fprintf(stderr, "Instrução inválida: 0x%08X em PC=0x%08X\n", inst, cpu->pc);
            cpu->running = false;
            return;
    }

    cpu->regs[0] = 0;  // x0 é sempre zero
    cpu->pc += 4;
}

void cpu_run(RiscvCpu *cpu) {
    while (cpu->running) {
        cpu_step(cpu);
    }
}

void cpu_dump_state(RiscvCpu *cpu) {
    printf("\n=== Estado da CPU RISC-V ===\n");
    printf("PC: 0x%08X\n\n", cpu->pc);
    printf("Registradores:\n");
    for (int i = 0; i < 32; i += 4) {
        printf("  %4s(x%02d)=%08X  %4s(x%02d)=%08X  %4s(x%02d)=%08X  %4s(x%02d)=%08X\n",
               reg_names[i], i, cpu->regs[i],
               reg_names[i+1], i+1, cpu->regs[i+1],
               reg_names[i+2], i+2, cpu->regs[i+2],
               reg_names[i+3], i+3, cpu->regs[i+3]);
    }
    printf("\n");
}
