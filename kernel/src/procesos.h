#ifndef KERNEL_PROCESOS_H
#define KERNEL_PROCESOS_H

#include <pthread.h>
#include <stdint.h>

enum estado_proceso {
    NEW = 0,
    READY = 1,
    SUSP_READY = 2,
    BLOCKED = 3,
    SUSP_BLOCKED = 4,
    EXEC = 5,
    EXIT = 6
};

typedef struct {
    uint32_t pid;
    pthread_mutex_t lock_estado;
    enum estado_proceso estado;
    uint16_t pc;
    uint16_t me[7];
    double mt[7];
} pcb_t;

typedef struct {
    void (*manejar_proceso_nuevo)(pcb_t *);                // Realizar acciones necesarias una vez que el proceso pasa a NEW
    void (*manejar_proceso_suspendido_bloqueado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a SUSP_BLOCKED
    void (*manejar_proceso_suspendido_listo)(pcb_t *);     // Realizar acciones necesarias una vez que el proceso pasa a SUSP_READY
    void (*manejar_proceso_finalizado)(pcb_t *);           // Realizar acciones necesarias una vez que el proceso pasa a EXIT
} planificador_largo_plazo_t;

typedef struct {
    void (*manejar_proceso_bloqueado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a BLOCKED
} planificador_mediano_plazo_t;

typedef struct {
    void (*manejar_proceso_listo)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a READY
} planificador_corto_plazo_t;

/**** PLANIFICADORES LARGO PLAZO ****/

// Planificador Largo Plazo: Manejar Proceso Nuevo - FIFO
void _plan_lp_mpn_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Bloqueado - FIFO
void _plan_lp_mpsb_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Listo - FIFO
void _plan_lp_mpsl_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Finalizado - FIFO
void _plan_lp_mpf_fifo(pcb_t * proceso);

// Planificador Largo Plazo: Manejar Proceso Nuevo - SJF
void _plan_lp_mpn_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Bloqueado - SJF
void _plan_lp_mpsb_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Listo - SJF
void _plan_lp_mpsl_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Finalizado - SJF
void _plan_lp_mpf_sjf(pcb_t * proceso);

extern planificador_largo_plazo_t planificador_largo_plazo_fifo;
extern planificador_largo_plazo_t planificador_largo_plazo_sjf;

#endif