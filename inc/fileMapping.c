#include "fileMapping.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct FileMapping
{
    int fd;
    size_t size;
    void *data;
};

FileMapping *fileMappingCreate(const char *fname, size_t size)
{
    int fd = open(fname, O_RDWR | O_CREAT | O_TRUNC, 0666);
    if (fd == -1)
    {
        perror("open");
        return NULL;
    }
    // новый файл пустой, а за концом файла mmap использовать нельзя (будет SIGBUS),
    // поэтому делаем файл нужного размера, он заполнится нулями
    if (ftruncate(fd, size) == -1)
    {
        perror("ftruncate");
        close(fd);
        return NULL;
    }
    close(fd);

    return fileMappingOpen(fname, size);
}

FileMapping *fileMappingOpen(const char *fname, size_t size)
{
    int fd = open(fname, O_RDWR);
    if (fd == -1)
    {
        perror("open");
        return NULL;
    }

    // MAP_SHARED - изменения видны всем процессам, которые отобразили этот файл
    void *data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED)
    {
        perror("mmap");
        close(fd);
        return NULL;
    }

    FileMapping *mapping = malloc(sizeof(FileMapping));
    if (mapping == NULL)
    {
        perror("malloc");
        munmap(data, size);
        close(fd);
        return NULL;
    }
    mapping->fd = fd;
    mapping->size = size;
    mapping->data = data;
    return mapping;
}

void *fileMappingGetPointer(FileMapping *mapping)
{
    return mapping->data;
}

void fileMappingClose(FileMapping *mapping)
{
    munmap(mapping->data, mapping->size);
    close(mapping->fd);
    free(mapping);
}
