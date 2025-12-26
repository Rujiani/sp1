# Makefile для diff
# Компиляция с USE_ASM=1 для ASM версии, без - для C версии

CC = gcc
CFLAGS = -Wall -Wextra -g
TARGET_ASM = diff_asm
TARGET_C = diff_c

.PHONY: all asm c clean test test-asm test-c

# По умолчанию собираем обе версии
all: asm c

# ASM версия (с ассемблерными вставками)
asm: $(TARGET_ASM)

$(TARGET_ASM): main.c
	$(CC) $(CFLAGS) -DUSE_ASM -o $(TARGET_ASM) main.c

# C версия (стандартные библиотечные функции)
c: $(TARGET_C)

$(TARGET_C): main.c
	$(CC) $(CFLAGS) -o $(TARGET_C) main.c

# Очистка
clean:
	rm -f $(TARGET_ASM) $(TARGET_C)
	rm -rf test_tmp

# Запуск тестов для обеих версий
test: all
	@echo "=== Тестирование ASM версии ==="
	./test.sh ./$(TARGET_ASM)
	@echo ""
	@echo "=== Тестирование C версии ==="
	./test.sh ./$(TARGET_C)

# Тест только ASM версии
test-asm: asm
	./test.sh ./$(TARGET_ASM)

# Тест только C версии
test-c: c
	./test.sh ./$(TARGET_C)

