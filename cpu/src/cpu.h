#ifndef __CPU_H
#define __CPU_H
#include <stdbool.h>
#include <stdint.h>

/**
 * Notifica a la CPU que una interrupción se solicitó para el proceso dado su ID.
 * @param id_proceso    Proceso a ser interrumpido.
 * 
 * @returns TRUE si el proceso recibe la interrupción, falso en caso contrario.
 */
bool notificar_interrupcion(uint32_t id_proceso);

typedef enum {
    DISPATCH_OK,
    DISPATCH_EN_PROGRESO,
    DISPATCH_CPU_BUSY,
    DISPATCH_CPU_INTERRUPTED,
} resultado_dispatch_t;

/**
 * Despacha un nuevo proceso a la CPU. Retorna cuando finaliza la ejecución del proceso
 * en esta ráfaga de CPU.
 */
resultado_dispatch_t despachar_proceso(uint32_t id_proceso, uint32_t pc);

/*
 * @brief       Comienza el procesamiento de la CPU.
 * 
 * @param   id      Identificador de la CPU. 
 * 
*/
int correr_cpu(const char* id);

#endif