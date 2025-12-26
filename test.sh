#!/bin/bash

# Тестовый скрипт для diff
# Использование: ./test.sh <путь_к_исполняемому_файлу>

set -e

DIFF_BIN="${1:-./diff_c}"
TEST_DIR="test_tmp"
PASSED=0
FAILED=0

# Цвета для вывода
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Функция для вывода результата теста
pass() {
    echo -e "${GREEN}[PASS]${NC} $1"
    PASSED=$((PASSED + 1))
}

fail() {
    echo -e "${RED}[FAIL]${NC} $1"
    echo -e "${YELLOW}  Ожидалось:${NC} $2"
    echo -e "${YELLOW}  Получено:${NC} $3"
    FAILED=$((FAILED + 1))
}

# Подготовка тестовой директории
setup() {
    rm -rf "$TEST_DIR"
    mkdir -p "$TEST_DIR"
    mkdir -p "$TEST_DIR/dir1"
    mkdir -p "$TEST_DIR/dir2"
    mkdir -p "$TEST_DIR/dir3"
}

# Очистка
cleanup() {
    rm -rf "$TEST_DIR"
}

# Проверяем что бинарник существует
if [ ! -x "$DIFF_BIN" ]; then
    echo -e "${RED}Ошибка: $DIFF_BIN не найден или не исполняемый${NC}"
    echo "Сначала скомпилируйте: make all"
    exit 1
fi

echo "========================================"
echo "Тестирование: $DIFF_BIN"
echo "========================================"

setup

# ============================================
# Тест 1: Идентичные файлы
# ============================================
echo "line1" > "$TEST_DIR/file1.txt"
echo "line2" >> "$TEST_DIR/file1.txt"
echo "line3" >> "$TEST_DIR/file1.txt"

cp "$TEST_DIR/file1.txt" "$TEST_DIR/file2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/file1.txt" "$TEST_DIR/file2.txt" 2>&1 || true)

# Проверяем что есть заголовок но нет изменений (строк с " - " или " + " после номера)
if echo "$OUTPUT" | grep -q "old_file" && ! echo "$OUTPUT" | grep -E "[0-9]+ - " && ! echo "$OUTPUT" | grep -E "[0-9]+ \+ "; then
    pass "Тест 1: Идентичные файлы"
else
    fail "Тест 1: Идентичные файлы" "Нет различий" "$OUTPUT"
fi

# ============================================
# Тест 2: Файлы с добавленной строкой
# ============================================
echo "line1" > "$TEST_DIR/old.txt"
echo "line2" >> "$TEST_DIR/old.txt"

echo "line1" > "$TEST_DIR/new.txt"
echo "line2" >> "$TEST_DIR/new.txt"
echo "line3" >> "$TEST_DIR/new.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/old.txt" "$TEST_DIR/new.txt" 2>&1 || true)

# Формат: "N + line3" где N - номер строки
if echo "$OUTPUT" | grep -qE "[0-9]+ \+ line3"; then
    pass "Тест 2: Добавленная строка"
else
    fail "Тест 2: Добавленная строка" "N + line3" "$OUTPUT"
fi

# ============================================
# Тест 3: Файлы с удалённой строкой
# ============================================
echo "line1" > "$TEST_DIR/old2.txt"
echo "line2" >> "$TEST_DIR/old2.txt"
echo "line3" >> "$TEST_DIR/old2.txt"

echo "line1" > "$TEST_DIR/new2.txt"
echo "line2" >> "$TEST_DIR/new2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/old2.txt" "$TEST_DIR/new2.txt" 2>&1 || true)

# Формат: "N - line3" где N - номер строки
if echo "$OUTPUT" | grep -qE "[0-9]+ - line3"; then
    pass "Тест 3: Удалённая строка"
else
    fail "Тест 3: Удалённая строка" "N - line3" "$OUTPUT"
fi

# ============================================
# Тест 4: Изменённая строка
# ============================================
echo "line1" > "$TEST_DIR/old3.txt"
echo "old_line" >> "$TEST_DIR/old3.txt"
echo "line3" >> "$TEST_DIR/old3.txt"

echo "line1" > "$TEST_DIR/new3.txt"
echo "new_line" >> "$TEST_DIR/new3.txt"
echo "line3" >> "$TEST_DIR/new3.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/old3.txt" "$TEST_DIR/new3.txt" 2>&1 || true)

if echo "$OUTPUT" | grep -q "old_line" && echo "$OUTPUT" | grep -q "new_line"; then
    pass "Тест 4: Изменённая строка"
else
    fail "Тест 4: Изменённая строка" "old_line и new_line" "$OUTPUT"
fi

# ============================================
# Тест 5: Brief режим - файлы идентичны
# ============================================
echo "same" > "$TEST_DIR/same1.txt"
echo "same" > "$TEST_DIR/same2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/same1.txt" "$TEST_DIR/same2.txt" -brief 2>&1 || true)

if ! echo "$OUTPUT" | grep -q "различаются"; then
    pass "Тест 5: Brief режим - идентичные файлы"
else
    fail "Тест 5: Brief режим - идентичные файлы" "Нет сообщения о различии" "$OUTPUT"
fi

# ============================================
# Тест 6: Brief режим - файлы различаются
# ============================================
echo "old" > "$TEST_DIR/diff1.txt"
echo "new" > "$TEST_DIR/diff2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/diff1.txt" "$TEST_DIR/diff2.txt" -brief 2>&1 || true)

if echo "$OUTPUT" | grep -q "различаются\|different"; then
    pass "Тест 6: Brief режим - различающиеся файлы"
else
    fail "Тест 6: Brief режим - различающиеся файлы" "Сообщение о различии" "$OUTPUT"
fi

# ============================================
# Тест 7: Пустой файл vs непустой
# ============================================
: > "$TEST_DIR/empty.txt"
echo "content" > "$TEST_DIR/nonempty.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/empty.txt" "$TEST_DIR/nonempty.txt" 2>&1 || true)

if echo "$OUTPUT" | grep -qE "[0-9]+ \+ content"; then
    pass "Тест 7: Пустой vs непустой файл"
else
    fail "Тест 7: Пустой vs непустой файл" "N + content" "$OUTPUT"
fi

# ============================================
# Тест 8: Сравнение директорий - идентичные
# ============================================
echo "file_content" > "$TEST_DIR/dir1/file.txt"
echo "file_content" > "$TEST_DIR/dir2/file.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/dir1" "$TEST_DIR/dir2" 2>&1 || true)

if ! echo "$OUTPUT" | grep -q "Только в"; then
    pass "Тест 8: Идентичные директории"
else
    fail "Тест 8: Идентичные директории" "Нет 'Только в'" "$OUTPUT"
fi

# ============================================
# Тест 9: Сравнение директорий - разный состав
# ============================================
echo "a" > "$TEST_DIR/dir1/unique1.txt"
echo "b" > "$TEST_DIR/dir3/unique2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/dir1" "$TEST_DIR/dir3" 2>&1 || true)

if echo "$OUTPUT" | grep -q "Только в"; then
    pass "Тест 9: Директории с разным составом файлов"
else
    fail "Тест 9: Директории с разным составом файлов" "'Только в' сообщение" "$OUTPUT"
fi

# ============================================
# Тест 10: Попытка сравнить файл с директорией
# ============================================
OUTPUT=$("$DIFF_BIN" "$TEST_DIR/file1.txt" "$TEST_DIR/dir1" 2>&1 || true)

if echo "$OUTPUT" | grep -q "нельзя сравнивать"; then
    pass "Тест 10: Файл vs директория - ошибка"
else
    fail "Тест 10: Файл vs директория - ошибка" "Сообщение об ошибке" "$OUTPUT"
fi

# ============================================
# Тест 11: Несуществующий файл
# ============================================
OUTPUT=$("$DIFF_BIN" "$TEST_DIR/nonexistent.txt" "$TEST_DIR/file1.txt" 2>&1 || true)

if echo "$OUTPUT" | grep -q "Ошибка\|ошибка\|Error\|error"; then
    pass "Тест 11: Несуществующий файл - ошибка"
else
    fail "Тест 11: Несуществующий файл - ошибка" "Сообщение об ошибке" "$OUTPUT"
fi

# ============================================
# Тест 12: Большой файл
# ============================================
seq 1 1000 > "$TEST_DIR/big1.txt"
seq 1 1000 > "$TEST_DIR/big2.txt"
echo "1001" >> "$TEST_DIR/big2.txt"

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/big1.txt" "$TEST_DIR/big2.txt" 2>&1 || true)

if echo "$OUTPUT" | grep -qE "[0-9]+ \+ 1001"; then
    pass "Тест 12: Большой файл с различием в конце"
else
    fail "Тест 12: Большой файл с различием в конце" "N + 1001" "$OUTPUT"
fi

# ============================================
# Тест 13: Множественные изменения
# ============================================
cat > "$TEST_DIR/multi_old.txt" << 'EOF'
header
line1
line2
line3
footer
EOF

cat > "$TEST_DIR/multi_new.txt" << 'EOF'
header
modified1
line2
modified3
new_line
footer
EOF

OUTPUT=$("$DIFF_BIN" "$TEST_DIR/multi_old.txt" "$TEST_DIR/multi_new.txt" 2>&1 || true)

# Считаем строки с изменениями (формат: "N - " или "N + ")
CHANGES=$(echo "$OUTPUT" | grep -cE "[0-9]+ [-+] " || true)
if [ "$CHANGES" -ge 3 ]; then
    pass "Тест 13: Множественные изменения"
else
    fail "Тест 13: Множественные изменения" ">=3 изменений" "$CHANGES изменений"
fi

# ============================================
# Тест 14: Проверка режима (ASM или C)
# ============================================
OUTPUT=$("$DIFF_BIN" "$TEST_DIR/file1.txt" "$TEST_DIR/file2.txt" 2>&1 || true)

if echo "$OUTPUT" | grep -q "\[Режим:"; then
    MODE=$(echo "$OUTPUT" | grep "\[Режим:" | head -1)
    pass "Тест 14: Отображение режима работы ($MODE)"
else
    fail "Тест 14: Отображение режима работы" "[Режим: ASM] или [Режим: C]" "$OUTPUT"
fi

# ============================================
# Итоги
# ============================================
cleanup

echo ""
echo "========================================"
echo -e "Результаты: ${GREEN}$PASSED пройдено${NC}, ${RED}$FAILED провалено${NC}"
echo "========================================"

if [ $FAILED -gt 0 ]; then
    exit 1
fi
exit 0

