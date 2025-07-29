#ifndef __CICLO_EJECUCION_H
#define __CICLO_EJECUCION_H

#include <cache.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <commons/string.h>
#include <instrucciones.h>
#include <memoria.h>
#include <memoria_fisica.h>
#include <stdint.h>
#include <utils/comunicaciones.h>
#include <utils/locks.h>

typedef struct {
    instruccion_cpu_t instruccion;
    t_list * argumentos;
} instruccion_decodificada_t;

extern pthread_mutex_t lock_queue_interrupciones_pendientes;
extern t_queue * interrupciones_pendientes;

extern uint32_t pid_actual;
extern uint32_t pc_actual;

void inicializar_estructuras_ciclo_ejecucion();
void finalizar_semaforos_ciclo_ejecucion();
t_paquete * ejecutar_proceso(uint32_t pid, uint32_t pc);
void loguear_execute(instruccion_decodificada_t * instruccion);

#endif