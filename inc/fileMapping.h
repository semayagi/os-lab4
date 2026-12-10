#pragma once
#include <stddef.h>

typedef struct FileMapping FileMapping;

/* Родитель: создаёт новый файл fname размером size байт и отображает его в память. */
FileMapping *fileMappingCreate(const char *fname, size_t size);

/* Дочерние процессы: открывают существующий файл и отображают его целиком. */
FileMapping *fileMappingOpen(const char *fname);

void *fileMappingGetPointer(FileMapping *mapping);
size_t fileMappingGetSize(FileMapping *mapping);

/* Снимает отображение (munmap). Возвращает 0 или -1 при ошибке. */
int fileMappingClose(FileMapping *mapping);
