#pragma once
#include <stddef.h>

#define BUF_SIZE 1024

// То, что лежит в общем файле. Его видят все три процесса.
typedef struct SharedData
{
    int finished;        // 1 - строк больше не будет, детям пора завершаться
    char data[BUF_SIZE]; // текущая строка
} SharedData;

typedef struct FileMapping FileMapping;

// parent: создаёт файл нужного размера и отображает его в память
FileMapping *fileMappingCreate(const char *fname, size_t size);
// child1, child2: отображают уже созданный файл
FileMapping *fileMappingOpen(const char *fname, size_t size);

void *fileMappingGetPointer(FileMapping *mapping);
void fileMappingClose(FileMapping *mapping);
