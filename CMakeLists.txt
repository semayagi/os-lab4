cmake_minimum_required(VERSION 3.20)
project(os_lab4 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

# Общий код (mmap-обёртка и сигналы) собираем один раз и линкуем во все программы.
add_library(ipc STATIC inc/fileMapping.c inc/shared.c)
target_include_directories(ipc PUBLIC inc)

add_executable(parent inc/parent.c)
add_executable(child1 inc/child1.c)
add_executable(child2 inc/child2.c)

target_link_libraries(parent PRIVATE ipc)
target_link_libraries(child1 PRIVATE ipc)
target_link_libraries(child2 PRIVATE ipc)
