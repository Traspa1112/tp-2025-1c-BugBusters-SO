#ifndef __CICLO_EJECUCION_H
#define __CICLO_EJECUCION_H

#include <commons/collections/list.h>
#include <utils/locks.h>
#include <kernel/kernel.h>
#include <stdint.h>

typedef enum {
    ERROR,
    MOTIVO_INTERRUPCION,
    MOTIVO_SYSCALL,
} motivo_desalojo_t;

typedef struct {
    uint32_t pid;
    uint32_t pc;
    motivo_desalojo_t motivo;
    syscall_t* syscall;
} estado_proceso_t;

void ejecutar_proceso(uint32_t pid, uint32_t pc);

#endif