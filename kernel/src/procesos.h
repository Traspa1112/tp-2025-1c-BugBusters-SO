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

#endif