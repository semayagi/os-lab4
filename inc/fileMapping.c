#include "fileMapping.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

struct FileMapping
{
    void *data;
    size_t size;
};

/* Общая часть: отображает уже открытый fd и закрывает его.
 * После mmap() дескриптор больше не нужен: отображение держит ссылку на файл само. */
static FileMapping *mapDescriptor(int fd, size_t size, const char *fname)
{
    void *data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED)
    {
        fprintf(stderr, "mmap(%s): %s\n", fname, strerror(errno));
        close(fd);
        return NULL;
    }
    if (close(fd) == -1)
        fprintf(stderr, "close(%s): %s\n", fname, strerror(errno));

    FileMapping *mapping = malloc(sizeof(FileMapping));
    if (mapping == NULL)
    {
        perror("malloc");
        munmap(data, size);
        return NULL;
    }
    mapping->data = data;
    mapping->size = size;
    return mapping;
}

FileMapping *fileMappingCreate(const char *fname, size_t size)
{
    /* O_EXCL: файл обязан быть новым, чужой файл (или симлинк) не перезапишем. */
    int fd = open(fname, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd == -1)
    {
        fprintf(stderr, "open(%s): %s\n", fname, strerror(errno));
        return NULL;
    }

    /* Новый файл пустой, а mmap за пределами файла даёт SIGBUS — растягиваем его.
     * ftruncate заполняет новое место нулями. */
    if (ftruncate(fd, (off_t)size) == -1)
    {
        fprintf(stderr, "ftruncate(%s): %s\n", fname, strerror(errno));
        close(fd);
        unlink(fname);
        return NULL;
    }

    FileMapping *mapping = mapDescriptor(fd, size, fname);
    if (mapping == NULL)
        unlink(fname);
    return mapping;
}

FileMapping *fileMappingOpen(const char *fname)
{
    int fd = open(fname, O_RDWR);
    if (fd == -1)
    {
        fprintf(stderr, "open(%s): %s\n", fname, strerror(errno));
        return NULL;
    }

    struct stat st;
    if (fstat(fd, &st) == -1)
    {
        fprintf(stderr, "fstat(%s): %s\n", fname, strerror(errno));
        close(fd);
        return NULL;
    }
    if (st.st_size == 0)
    {
        fprintf(stderr, "%s: файл пустой, отображать нечего\n", fname);
        close(fd);
        return NULL;
    }

    return mapDescriptor(fd, (size_t)st.st_size, fname);
}

void *fileMappingGetPointer(FileMapping *mapping)
{
    return mapping->data;
}

size_t fileMappingGetSize(FileMapping *mapping)
{
    return mapping->size;
}

int fileMappingClose(FileMapping *mapping)
{
    int result = 0;
    if (munmap(mapping->data, mapping->size) == -1)
    {
        perror("munmap");
        result = -1;
    }
    free(mapping);
    return result;
}
