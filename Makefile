CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11
DEBUG_FLAGS = -g -DDEBUG

TARGET = riscv_emu
SOURCES = main.c riscv_emu.c
HEADERS = riscv_emu.h
OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean debug run run-hello run-fib run-debug

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

debug: CFLAGS += $(DEBUG_FLAGS)
debug: $(TARGET)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJECTS) *.bin

# Comandos de execução
run: $(TARGET)
	./$(TARGET) -s

run-hello: $(TARGET)
	./$(TARGET) -h

run-fib: $(TARGET)
	./$(TARGET) -fib

run-debug: $(TARGET)
	./$(TARGET) -s -d

help:
	@echo "Emulador RISC-V (RV32I)"
	@echo ""
	@echo "Comandos disponíveis:"
	@echo "  make          - Compila o emulador"
	@echo "  make debug    - Compila com símbolos de debug"
	@echo "  make clean    - Remove arquivos compilados"
	@echo "  make run      - Executa programa de soma (5+7)"
	@echo "  make run-hello - Executa Hello World"
	@echo "  make run-fib  - Executa Fibonacci(10)"
	@echo "  make run-debug - Executa em modo debug"
	@echo ""
	@echo "Uso direto:"
	@echo "  ./riscv_emu -f <arquivo.bin>  - Carrega arquivo binário"
	@echo "  ./riscv_emu -s                - Programa de soma"
	@echo "  ./riscv_emu -h                - Hello World"
	@echo "  ./riscv_emu -fib              - Fibonacci"
	@echo "  ./riscv_emu -d                - Modo debug"
