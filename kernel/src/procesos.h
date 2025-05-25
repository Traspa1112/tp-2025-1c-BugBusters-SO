#ifndef KERNEL_PROCESOS_H
#define KERNEL_PROCESOS_H

#include <commons/collections/queue.h>
#include <pthread.h>
#include <stdint.h>
#include <utils/init.h>

enum estado_proceso {
    NEW = 0,
    READY = 1,
    SUSP_READY = 2,
    BLOCKED = 3,
    SUSP_BLOCKED = 4,
    RUNNING = 5,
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
    void (*inicializar_estructuras)();
    void (*verificar_si_puede_ingresar_proceso_nuevo)();
    void (*manejar_proceso_nuevo)(pcb_t *);      // Realizar acciones necesarias una vez que el proceso pasa a NEW
    void (*manejar_proceso_finalizado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a EXIT
    /*
        Si bien estas deberían ser responsabilidades del planificador de mediano plazo,
        debido a que se pide que compartan algoritmo
        es conveniente que las responsabildiades sean absorbidas por el de largo plazo.
    */
    void (*manejar_proceso_suspendido_bloqueado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a SUSP_BLOCKED
    void (*manejar_proceso_suspendido_listo)(pcb_t *);     // Realizar acciones necesarias una vez que el proceso pasa a SUSP_READY
} planificador_largo_plazo_t;

typedef struct {
    void (*inicializar_estructuras)();
    void (*manejar_proceso_bloqueado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a BLOCKED
} planificador_mediano_plazo_t;

typedef struct {
    void (*inicializar_estructuras)();
    void (*manejar_proceso_listo)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a READY
} planificador_corto_plazo_t;

extern planificador_largo_plazo_t planificador_largo_plazo;
extern planificador_mediano_plazo_t planificador_mediano_plazo;
extern planificador_corto_plazo_t planificador_corto_plazo;

extern planificador_largo_plazo_t planificador_largo_plazo_fifo;
extern planificador_largo_plazo_t planificador_largo_plazo_pmcp;

extern planificador_mediano_plazo_t planificador_mediano_plazo_utn;

extern planificador_corto_plazo_t planificador_corto_plazo_fifo;
extern planificador_corto_plazo_t planificador_corto_plazo_sjf;

#endif