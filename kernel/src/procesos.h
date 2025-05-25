#ifndef KERNEL_PROCESOS_H
#define KERNEL_PROCESOS_H

#include <stdint.h>

enum estado_proceso {
    NEW = 0,
    READY = 1,
    SUSP_READY = 2,
    BLOCKED = 3,
    SUSP_BLOCKED = 4,
    EXEC = 5,
    SYSCALL_EXIT = 6
};

typedef struct {
    uint32_t pid;
    enum estado_proceso estado;
    uint16_t pc;
    uint16_t me[7];
    double mt[7];
} pcb_t;

#endif