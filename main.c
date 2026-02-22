#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "riscv_emu.h"

// Programa simples: soma dois números e imprime
static uint32_t simple_program[] = {
    0x00500513,  // addi a0, x0, 5       ; a0 = 5
    0x00700593,  // addi a1, x0, 7       ; a1 = 7
    0x00B50633,  // add a2, a0, a1       ; a2 = a0 + a1 = 12
    0x00060513,  // addi a0, a2, 0       ; a0 = a2 (resultado)
    0x00100893,  // addi a7, x0, 1       ; syscall print_int
    0x00000073,  // ecall                ; imprime a0
    0x00A00893,  // addi a7, x0, 10      ; syscall exit
    0x00000073,  // ecall                ; sai
};

// Programa Hello World
static uint32_t hello_program[] = {
    // Carrega endereço da string em a0 (string está em 0x1000)
    0x00001537,  // lui a0, 0x1          ; a0 = 0x1000
    0x00400893,  // addi a7, x0, 4       ; syscall print_string
    0x00000073,  // ecall                ; imprime a string
    0x00A00893,  // addi a7, x0, 10      ; syscall exit
    0x00000073,  // ecall                ; sai
};

// String "Hello, RISC-V!\n"
static uint8_t hello_string[] = "Hello, RISC-V!\n";

// Programa de Fibonacci correto
// fib(10) = 55
// Algoritmo: a=fib(i-1), b=fib(i). Começa com a=0,b=1 (i=1), itera até i=n
static uint32_t fib_correct[] = {
    // Índice 0, addr 0x00: n = 10
    0x00A00513,  // addi a0, x0, 10     ; n = 10 (queremos fib(10))

    // Índice 1, addr 0x04: a = 0 (fib(0))
    0x00000613,  // addi a2, x0, 0      ; a = 0

    // Índice 2, addr 0x08: b = 1 (fib(1))
    0x00100693,  // addi a3, x0, 1      ; b = 1

    // Índice 3, addr 0x0C: i = 1
    0x00100713,  // addi a4, x0, 1      ; i = 1

    // Índice 4, addr 0x10: loop - se i >= n, pula para done (addr 0x28)
    // offset = 0x28 - 0x10 = 24 bytes
    // B-type: imm[12|10:5] rs2 rs1 funct3 imm[4:1|11] opcode
    // offset=24, imm=24, imm[12:1]=12=0b000000001100
    // imm[12]=0, imm[11]=0, imm[10:5]=0b000001, imm[4:1]=0b1100
    // rs2=a0=10, rs1=a4=14, funct3=101
    // = 0_000001_01010_01110_101_1100_0_1100011 = 0x00A75C63
    0x00A75C63,  // bge a4, a0, +24     ; se i >= n, salta para done

    // Índice 5, addr 0x14: t5 = a + b
    0x00D60F33,  // add t5, a2, a3      ; t5 = a + b

    // Índice 6, addr 0x18: a = b
    0x00068613,  // addi a2, a3, 0      ; a = b

    // Índice 7, addr 0x1C: b = t5
    0x000F0693,  // addi a3, t5, 0      ; b = t5

    // Índice 8, addr 0x20: i++
    0x00170713,  // addi a4, a4, 1      ; i++

    // Índice 9, addr 0x24: volta para loop (addr 0x10)
    // offset = 0x10 - 0x24 = -20 bytes
    // J-type: imm[20|10:1|11|19:12] rd opcode
    // -20 = 0xFFFFFFEC, em 21 bits sinalizado
    // imm[20]=1, imm[19:12]=0xFF, imm[11]=1, imm[10:1]=0b1111110110
    // = 1_1111110110_1_11111111_00000_1101111 = 0xFEDFF06F
    0xFEDFF06F,  // jal x0, -20         ; volta para loop

    // Índice 10, addr 0x28: done - resultado está em b (a3)
    0x00068513,  // addi a0, a3, 0      ; a0 = b (resultado)

    // Índice 11, addr 0x2C: syscall print_int
    0x00100893,  // addi a7, x0, 1

    // Índice 12, addr 0x30: ecall
    0x00000073,  // ecall

    // Índice 13, addr 0x34: newline char
    0x00A00513,  // addi a0, x0, 10     ; '\n'

    // Índice 14, addr 0x38: syscall print_char
    0x00B00893,  // addi a7, x0, 11

    // Índice 15, addr 0x3C: ecall
    0x00000073,  // ecall

    // Índice 16, addr 0x40: syscall exit
    0x00A00893,  // addi a7, x0, 10

    // Índice 17, addr 0x44: ecall
    0x00000073,  // ecall
};

// Carrega um arquivo binário RISC-V
bool load_binary_file(RiscvCpu *cpu, const char *filename, uint32_t addr) {
    FILE *f = fopen(filename, "rb");
    if (!f) {
        fprintf(stderr, "Erro ao abrir arquivo: %s\n", filename);
        return false;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    uint8_t *buffer = malloc(size);
    if (!buffer) {
        fclose(f);
        return false;
    }

    fread(buffer, 1, size, f);
    fclose(f);

    bool result = cpu_load_program(cpu, buffer, size, addr);
    free(buffer);
    return result;
}

void print_usage(const char *prog) {
    printf("Emulador RISC-V (RV32I)\n");
    printf("Uso: %s [opções]\n\n", prog);
    printf("Opções:\n");
    printf("  -f <arquivo>  Carrega e executa um arquivo binário\n");
    printf("  -d            Modo debug (mostra estado após cada instrução)\n");
    printf("  -s            Executa programa simples de soma\n");
    printf("  -h            Executa programa Hello World\n");
    printf("  -fib          Executa programa Fibonacci\n");
    printf("  --help        Mostra esta ajuda\n");
}

int main(int argc, char *argv[]) {
    RiscvCpu *cpu = cpu_create();
    if (!cpu) {
        fprintf(stderr, "Erro ao criar CPU\n");
        return 1;
    }

    bool debug = false;
    bool loaded = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-d") == 0) {
            debug = true;
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            if (load_binary_file(cpu, argv[++i], 0)) {
                loaded = true;
            }
        } else if (strcmp(argv[i], "-s") == 0) {
            cpu_load_program(cpu, (uint8_t*)simple_program, sizeof(simple_program), 0);
            printf("Executando: soma de 5 + 7\n");
            loaded = true;
        } else if (strcmp(argv[i], "-h") == 0) {
            cpu_load_program(cpu, (uint8_t*)hello_program, sizeof(hello_program), 0);
            // Carrega a string em 0x1000
            memcpy(&cpu->memory[0x1000], hello_string, sizeof(hello_string));
            loaded = true;
        } else if (strcmp(argv[i], "-fib") == 0) {
            cpu_load_program(cpu, (uint8_t*)fib_correct, sizeof(fib_correct), 0);
            printf("Executando: Fibonacci(10)\n");
            loaded = true;
        } else if (strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            cpu_destroy(cpu);
            return 0;
        }
    }

    if (!loaded) {
        // Executa o programa simples por padrão
        cpu_load_program(cpu, (uint8_t*)simple_program, sizeof(simple_program), 0);
        printf("Executando programa padrão: soma de 5 + 7\n");
    }

    if (debug) {
        printf("Modo debug ativado\n");
        cpu_dump_state(cpu);

        while (cpu->running) {
            printf("Próxima instrução em PC=0x%08X: 0x%08X\n",
                   cpu->pc, mem_read32(cpu, cpu->pc));
            cpu_step(cpu);
            cpu_dump_state(cpu);
        }
    } else {
        cpu_run(cpu);
    }

    printf("\n=== Execução finalizada ===\n");
    cpu_dump_state(cpu);

    cpu_destroy(cpu);
    return 0;
}
