#ifndef __CICLO_EJECUCION_H
#define __CICLO_EJECUCION_H

#include <commons/collections/list.h>
#include <commons/string.h>
#include <instrucciones.h>
#include <kernel.h>
#include <stdint.h>
#include <utils/comunicaciones.h>
#include <utils/locks.h>

typedef struct {
    instruccion_cpu_t instruccion;
    t_list * argumentos;
} instruccion_decodificada_t;

extern uint32_t pid_actual;
extern uint32_t pc_actual;

t_paquete * ejecutar_proceso(uint32_t pid, uint32_t pc);

#endif