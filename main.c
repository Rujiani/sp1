#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>

#define INITIAL_LINES 100
#define INITIAL_LINE_LENGTH 256
#define TABLE_SIZE 2000
#define MAX_PATH_LENGTH 1024
#define MAX_FILES 1000

typedef struct {
    char **lines;
    int count;
    int capacity;
} FileContent;

typedef struct HashEntry {
    char *key;
    int count_old;
    int count_new;
    int first_old_pos;
    int first_new_pos;
    struct HashEntry *next;
} HashEntry;

struct linux_dirent {
    long           d_ino;
    off_t          d_off;
    unsigned short d_reclen;
    char           d_name[];
};

/* ==================== Типы указателей на функции ==================== */
typedef int (*open_func_t)(const char *pathname, int64_t flags);
typedef int (*close_func_t)(int64_t fd);
typedef ssize_t (*read_func_t)(int64_t fd, void *buf, size_t count);
typedef int (*getdents_func_t)(unsigned int fd, struct linux_dirent *dirp, unsigned int count);

/* ==================== ASM версии функций ==================== */
int asm_open(const char *pathname, int64_t flags) {
    int64_t fd;

    asm volatile (
        "movq $2, %%rax\n"
        "movq %1, %%rdi\n"
        "movq %2, %%rsi\n"
        "movq $0, %%rdx\n"
        "syscall\n"
        "movq %%rax, %0\n"
        : "=r" (fd)
        : "r" (pathname), "r" (flags)
        : "rax", "rdi", "rsi", "rdx", "rcx", "r11", "memory"
    );

    return fd;
}

int asm_close(int64_t fd) {
    int64_t result;

    asm volatile (
        "movq $3, %%rax\n"
        "movq %1, %%rdi\n"
        "syscall\n"
        "movq %%rax, %0\n"
        : "=r" (result)
        : "r" (fd)
        : "rax", "rdi", "rcx", "r11", "memory"
    );

    return result;
}

ssize_t asm_read(int64_t fd, void *buf, size_t count) {
    ssize_t result;

    asm volatile (
        "movq $0, %%rax\n"
        "movq %1, %%rdi\n"
        "movq %2, %%rsi\n"
        "movq %3, %%rdx\n"
        "syscall\n"
        "movq %%rax, %0\n"
        : "=r" (result)
        : "r" (fd), "r" (buf), "r" (count)
        : "rax", "rdi", "rsi", "rdx", "rcx", "r11", "memory"
    );

    return result;
}

int asm_getdents(unsigned int fd, struct linux_dirent *dirp, unsigned int count) {
    int result;

    asm volatile (
        "movq $78, %%rax\n"
        "movl %1, %%edi\n"
        "movq %2, %%rsi\n"
        "movl %3, %%edx\n"
        "syscall\n"
        "movl %%eax, %0\n"
        : "=r" (result)
        : "r" (fd), "r" (dirp), "r" (count)
        : "rax", "rdi", "rsi", "rdx", "rcx", "r11", "memory"
    );

    return result;
}

/* ==================== C версии функций ==================== */
int c_open(const char *pathname, int64_t flags) {
    return open(pathname, (int)flags);
}

int c_close(int64_t fd) {
    return close((int)fd);
}

ssize_t c_read(int64_t fd, void *buf, size_t count) {
    return read((int)fd, buf, count);
}

int c_getdents(unsigned int fd, struct linux_dirent *dirp, unsigned int count) {
    /* C версия использует readdir через opendir/readdir */
    /* Эта функция-обертка не используется напрямую в C режиме */
    /* Вместо этого используется get_directory_files_c */
    (void)fd;
    (void)dirp;
    (void)count;
    return -1;
}

/* ==================== Глобальные указатели на функции ==================== */
#ifdef USE_ASM
    open_func_t    sys_open    = asm_open;
    close_func_t   sys_close   = asm_close;
    read_func_t    sys_read    = asm_read;
    getdents_func_t sys_getdents = asm_getdents;
    #define USE_ASM_GETDENTS 1
#else
    open_func_t    sys_open    = c_open;
    close_func_t   sys_close   = c_close;
    read_func_t    sys_read    = c_read;
    getdents_func_t sys_getdents = c_getdents;
    #define USE_ASM_GETDENTS 0
#endif

/* ==================== Функции работы с директориями ==================== */
int get_directory_files_asm(const char *dir_path, char *files[], int max_files) {
    int fd = asm_open(dir_path, O_RDONLY | O_DIRECTORY);
    if (fd < 0) {
        return -1;
    }

    char buffer[4096];
    int file_count = 0;
    struct linux_dirent *dirp;
    int bytes_read;

    while ((bytes_read = asm_getdents(fd, (struct linux_dirent *)buffer, sizeof(buffer))) > 0) {
        int pos = 0;
        while (pos < bytes_read) {
            dirp = (struct linux_dirent *)(buffer + pos);

            if (strcmp(dirp->d_name, ".") != 0 && strcmp(dirp->d_name, "..") != 0) {
                if (file_count < max_files) {
                    files[file_count] = malloc(strlen(dirp->d_name) + 1);
                    if (files[file_count]) {
                        strcpy(files[file_count], dirp->d_name);
                        file_count++;
                    }
                }
            }

            pos += dirp->d_reclen;
        }
    }

    asm_close(fd);
    return file_count;
}

int get_directory_files_c(const char *dir_path, char *files[], int max_files) {
    DIR *dir = opendir(dir_path);
    if (dir == NULL) {
        return -1;
    }

    int file_count = 0;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL && file_count < max_files) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            files[file_count] = malloc(strlen(entry->d_name) + 1);
            if (files[file_count]) {
                strcpy(files[file_count], entry->d_name);
                file_count++;
            }
        }
    }

    closedir(dir);
    return file_count;
}

/* Выбор функции через указатель */
#ifdef USE_ASM
    int (*get_directory_files)(const char *, char *[], int) = get_directory_files_asm;
#else
    int (*get_directory_files)(const char *, char *[], int) = get_directory_files_c;
#endif

/* ==================== Проверка директории ==================== */
int is_directory_asm(const char *path) {
    struct stat statbuf;
    int fd = asm_open(path, O_RDONLY);
    if (fd < 0) {
        return 0;
    }
    
    int result;
    asm volatile (
        "movq $5, %%rax\n"
        "movl %1, %%edi\n"
        "movq %2, %%rsi\n"
        "syscall\n"
        "movl %%eax, %0\n"
        : "=r" (result)
        : "r" (fd), "r" (&statbuf)
        : "rax", "rdi", "rsi", "rcx", "r11", "memory"
    );

    asm_close(fd);

    if (result != 0) {
        return 0;
    }

    return S_ISDIR(statbuf.st_mode);
}

int is_directory_c(const char *path) {
    struct stat statbuf;
    if (stat(path, &statbuf) != 0) {
        return 0;
    }
    return S_ISDIR(statbuf.st_mode);
}

/* Выбор функции через указатель */
#ifdef USE_ASM
    int (*is_directory)(const char *) = is_directory_asm;
#else
    int (*is_directory)(const char *) = is_directory_c;
#endif

/* ==================== Хеш-таблица ==================== */
unsigned int hash(const char *str) {
    unsigned int hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c;
    return hash % TABLE_SIZE;
}

/* ==================== Работа с содержимым файла ==================== */
void init_file_content(FileContent *content) {
    content->lines = malloc(INITIAL_LINES * sizeof(char *));
    content->count = 0;
    content->capacity = INITIAL_LINES;
}

void free_file_content(FileContent *content) {
    for (int i = 0; i < content->count; i++) {
        free(content->lines[i]);
    }
    free(content->lines);
    content->count = 0;
    content->capacity = 0;
}

void add_line_to_content(FileContent *content, const char *line, int length) {
    if (content->count >= content->capacity) {
        int new_capacity = content->capacity * 2;
        char **new_lines = realloc(content->lines, new_capacity * sizeof(char *));
        if (!new_lines) return;
        content->lines = new_lines;
        content->capacity = new_capacity;
    }

    char *line_copy = malloc(length + 1);
    if (!line_copy) return;
    memcpy(line_copy, line, length);
    line_copy[length] = '\0';
    content->lines[content->count++] = line_copy;
}

/* ==================== Чтение файла ==================== */
int read_file_impl(const char *filename, FileContent *content, 
                   open_func_t open_fn, read_func_t read_fn, close_func_t close_fn) {
    int fd = open_fn(filename, O_RDONLY);
    if (fd < 0) {
        return -1;
    }

    init_file_content(content);

    char buffer[4096];
    char *current_line = malloc(INITIAL_LINE_LENGTH);
    int line_capacity = INITIAL_LINE_LENGTH;
    int line_pos = 0;
    ssize_t bytes_read;

    while ((bytes_read = read_fn(fd, buffer, sizeof(buffer))) > 0) {
        for (int i = 0; i < bytes_read; i++) {
            if (buffer[i] == '\n') {
                if (line_pos > 0) {
                    add_line_to_content(content, current_line, line_pos);
                }
                line_pos = 0;
            } else {
                if (line_pos >= line_capacity - 1) {
                    int new_capacity = line_capacity * 2;
                    char *new_line = realloc(current_line, new_capacity);
                    if (!new_line) {
                        free(current_line);
                        close_fn(fd);
                        return -1;
                    }
                    current_line = new_line;
                    line_capacity = new_capacity;
                }
                current_line[line_pos++] = buffer[i];
            }
        }
    }

    if (line_pos > 0) {
        add_line_to_content(content, current_line, line_pos);
    }

    free(current_line);
    close_fn(fd);
    return 0;
}

int read_file(const char *filename, FileContent *content) {
    return read_file_impl(filename, content, sys_open, sys_read, sys_close);
}

/* ==================== Хеш-таблица для diff ==================== */
void build_hash_table(FileContent *old_file, FileContent *new_file, HashEntry **table) {
    for (int i = 0; i < TABLE_SIZE; i++) {
        table[i] = NULL;
    }

    for (int i = 0; i < old_file->count; i++) {
        unsigned int idx = hash(old_file->lines[i]);
        HashEntry *entry = table[idx];
        HashEntry *prev = NULL;

        while (entry != NULL && strcmp(entry->key, old_file->lines[i]) != 0) {
            prev = entry;
            entry = entry->next;
        }

        if (entry == NULL) {
            entry = malloc(sizeof(HashEntry));
            entry->key = old_file->lines[i];
            entry->count_old = 1;
            entry->count_new = 0;
            entry->first_old_pos = i;
            entry->first_new_pos = -1;
            entry->next = NULL;

            if (prev == NULL)
                table[idx] = entry;
            else
                prev->next = entry;
        } else {
            entry->count_old++;
        }
    }

    for (int i = 0; i < new_file->count; i++) {
        unsigned int idx = hash(new_file->lines[i]);
        HashEntry *entry = table[idx];
        HashEntry *prev = NULL;

        while (entry != NULL && strcmp(entry->key, new_file->lines[i]) != 0) {
            prev = entry;
            entry = entry->next;
        }

        if (entry == NULL) {
            entry = malloc(sizeof(HashEntry));
            entry->key = new_file->lines[i];
            entry->count_old = 0;
            entry->count_new = 1;
            entry->first_old_pos = -1;
            entry->first_new_pos = i;
            entry->next = NULL;

            if (prev == NULL)
                table[idx] = entry;
            else
                prev->next = entry;
        } else {
            entry->count_new++;
            if (entry->first_new_pos == -1) {
                entry->first_new_pos = i;
            }
        }
    }
}

void free_hash_table(HashEntry **table) {
    for (int i = 0; i < TABLE_SIZE; i++) {
        HashEntry *entry = table[i];
        while (entry != NULL) {
            HashEntry *next = entry->next;
            free(entry);
            entry = next;
        }
        table[i] = NULL;
    }
}

/* ==================== Алгоритм diff ==================== */
int diff_brief(FileContent *old_file, FileContent *new_file) {
    if (old_file->count != new_file->count) {
        printf("Files different!\n");
        return 0;
    }

    for (int i = 0; i < old_file->count; i++) {
        if (strcmp(old_file->lines[i], new_file->lines[i]) != 0) {
            printf("Files different!\n");
            return 0;
        }
    }

    return 1;
}

void heckel_diff(FileContent *old_file, FileContent *new_file, int brief_mode, const char *label1, const char *label2) {
    if (brief_mode) {
        if (diff_brief(old_file, new_file)) {
            return;
        } else {
            printf("Файлы %s и %s различаются\n", label1, label2);
            return;
        }
    }

    HashEntry *hash_table[TABLE_SIZE];
    int *old_refs = malloc(old_file->count * sizeof(int));
    int *new_refs = malloc(new_file->count * sizeof(int));
    int *old_matched = calloc(old_file->count, sizeof(int));
    int *new_matched = calloc(new_file->count, sizeof(int));

    for (int i = 0; i < old_file->count; i++) {
        old_refs[i] = -1;
    }
    for (int i = 0; i < new_file->count; i++) {
        new_refs[i] = -1;
    }

    build_hash_table(old_file, new_file, hash_table);

    for (int i = 0; i < TABLE_SIZE; i++) {
        HashEntry *entry = hash_table[i];
        while (entry != NULL) {
            if (entry->count_old == 1 && entry->count_new == 1) {
                old_refs[entry->first_old_pos] = entry->first_new_pos;
                new_refs[entry->first_new_pos] = entry->first_old_pos;
                old_matched[entry->first_old_pos] = 1;
                new_matched[entry->first_new_pos] = 1;
            }
            entry = entry->next;
        }
    }

    free_hash_table(hash_table);

    printf("--- %s\n", "old_file");
    printf("+++ %s\n", "new_file");
    printf("================================\n");

    int i = 0, j = 0;

    while (i < old_file->count || j < new_file->count) {
        if (i < old_file->count && j < new_file->count && old_refs[i] == j) {
            i++;
            j++;
        } else {
            if (i < old_file->count && !old_matched[i]) {
                printf("%d - %s\n", i + 1, old_file->lines[i]);
                i++;
            }
            else if (j < new_file->count && !new_matched[j]) {
                printf("%d + %s\n", j + 1, new_file->lines[j]);
                j++;
            }
            else if (i < old_file->count && j < new_file->count) {
                printf("%d - %s\n", i + 1, old_file->lines[i]);
                printf("%d + %s\n", j + 1, new_file->lines[j]);
                i++;
                j++;
            }
            else if (i < old_file->count) {
                printf("%d - %s\n", i + 1, old_file->lines[i]);
                i++;
            }
            else if (j < new_file->count) {
                printf("%d + %s\n", j + 1, new_file->lines[j]);
                j++;
            }
        }
    }

    free(old_refs);
    free(new_refs);
    free(old_matched);
    free(new_matched);
}

/* ==================== Сравнение файлов и директорий ==================== */
void compare_files(const char *file1, const char *file2, int brief_mode) {
    FileContent content1, content2;

    if (read_file(file1, &content1) != 0) {
        printf("Ошибка чтения файла: %s\n", file1);
        return;
    }

    if (read_file(file2, &content2) != 0) {
        printf("Ошибка чтения файла: %s\n", file2);
        free_file_content(&content1);
        return;
    }

    heckel_diff(&content1, &content2, brief_mode, file1, file2);

    free_file_content(&content1);
    free_file_content(&content2);
}

void compare_directories(const char *dir1, const char *dir2, int brief_mode) {
    char *files1[MAX_FILES];
    char *files2[MAX_FILES];

    int count1 = get_directory_files(dir1, files1, MAX_FILES);
    int count2 = get_directory_files(dir2, files2, MAX_FILES);

    if (count1 < 0 || count2 < 0) {
        printf("Ошибка чтения каталога\n");
        return;
    }

    int found_diff = 0;

    for (int i = 0; i < count1; i++) {
        int found = 0;
        for (int j = 0; j < count2; j++) {
            if (strcmp(files1[i], files2[j]) == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (brief_mode) {
                found_diff = 1;
            } else {
                printf("Только в %s: %s\n", dir1, files1[i]);
            }
        }
    }

    for (int i = 0; i < count2; i++) {
        int found = 0;
        for (int j = 0; j < count1; j++) {
            if (strcmp(files2[i], files1[j]) == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (brief_mode) {
                found_diff = 1;
            } else {
                printf("Только в %s: %s\n", dir2, files2[i]);
            }
        }
    }

    if (brief_mode) {
        if (found_diff) {
            printf("Каталоги %s и %s различаются\n", dir1, dir2);
        } else {
            printf("Каталоги %s и %s идентичны\n", dir1, dir2);
        }
    }

    for (int i = 0; i < count1; i++) {
        free(files1[i]);
    }
    for (int i = 0; i < count2; i++) {
        free(files2[i]);
    }
}

/* ==================== Main ==================== */
int main(int argc, char *argv[]) {
#ifdef USE_ASM
    printf("[Режим: ASM]\n");
#else
    printf("[Режим: C]\n");
#endif

    if (argc < 3) {
        printf("Использование: %s <файл1/дир1> <файл2/дир2> [-brief]\n", argv[0]);
        printf("Опции:\n");
        printf("  -brief  - показать только различаются ли файлы/каталоги\n");
        return 1;
    }

    int brief_mode = 0;

    if (argc == 4 && strcmp(argv[3], "-brief") == 0) {
        brief_mode = 1;
    }

    const char *path1 = argv[1];
    const char *path2 = argv[2];

    int is_dir1 = is_directory(path1);
    int is_dir2 = is_directory(path2);

    if (is_dir1 && is_dir2) {
        compare_directories(path1, path2, brief_mode);
    } else if (!is_dir1 && !is_dir2) {
        compare_files(path1, path2, brief_mode);
    } else {
        printf("Ошибка: нельзя сравнивать файл с каталогом\n");
        printf("%s - %s\n", path1, is_dir1 ? "каталог" : "файл");
        printf("%s - %s\n", path2, is_dir2 ? "каталог" : "файл");
        return 1;
    }

    return 0;
}
