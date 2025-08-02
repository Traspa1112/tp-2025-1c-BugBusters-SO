#ifndef KERNEL_PROCESOS_H
#define KERNEL_PROCESOS_H

#include <commons/collections/queue.h>
#include <cpu.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdint.h>
#include <sys/time.h>
#include <utils/config.h>
#include <utils/init.h>
#include <utils/locks.h>
#include <utils/timestamp.h>

enum estado_proceso {
    NEW = 0,
    READY = 1,
    SUSP_READY = 2,
    BLOCKED = 3,
    SUSP_BLOCKED = 4,
    EXEC = 5,
    EXIT = 6
};
static const char * estado_proceso[] = {
    "NEW",
    "READY",
    "SUSP_READY",
    "BLOCKED",
    "SUSP_BLOCKED",
    "EXEC",
    "EXIT",
};

typedef struct pcb {
    uint32_t pid;
    pthread_mutex_t lock_estado;
    char * nombre_archivo_codigo_fuente;
    enum estado_proceso estado;
    pthread_mutex_t lock_condicion_bloqueado;
    pthread_cond_t cond_bloqueado;
    bool cancelar_suspension;
    pthread_t hilo_suspension;
    sem_t sem_hilo_suspension_seteado;
    sem_t sem_hilo_suspension_iniciado;
    pthread_mutex_t lock_flag_desalojo;
    bool flag_desalojo;
    double acumulador_tiempo_desalojo; // Guarda el tiempo si ocurre un cambio de estado por desalojo en vez de si ejecuto una syscall
    uint32_t espacio_memoria;
    double tiempo_real_ejecutado_anterior; // TODO: Inicializar en -1 para el correcto cálculo de estimaciones
    uint64_t timestamp_inicio_estado_actual;
    double estimacion_actual;
    uint32_t pc;
    uint16_t me[7];
    uint64_t mt[7];
    struct cpu * cpu;
} pcb_t;

typedef struct {
    void (*inicializar_estructuras)();
    void (*verificar_si_puede_ingresar_proceso_nuevo)();
    void (*manejar_proceso_nuevo)(pcb_t *);      // Realizar acciones necesarias una vez que el proceso pasa a NEW
    void (*manejar_proceso_finalizado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a EXIT
} planificador_largo_plazo_t;

typedef struct {
    void (*inicializar_estructuras)();
    void (*verificar_si_puede_ingresar_proceso_susp_listo)();
    void (*manejar_proceso_bloqueado)(pcb_t *);            // Realizar acciones necesarias una vez que el proceso pasa a BLOCKED
    void (*manejar_proceso_suspendido_bloqueado)(pcb_t *); // Realizar acciones necesarias una vez que el proceso pasa a SUSP_BLOCKED
    void (*manejar_proceso_suspendido_listo)(pcb_t *);     // Realizar acciones necesarias una vez que el proceso pasa a SUSP_READY
    bool (*hay_procesos_esperando_para_ingresar)();
} planificador_mediano_plazo_t;

typedef struct {
    void (*inicializar_estructuras)();
    void (*manejar_proceso_listo)(pcb_t *);    // Realizar acciones necesarias una vez que el proceso pasa a READY
    void (*ejecutar_procesos_si_es_posible)(); // Verifica si hay una CPU libre, en ese caso, selecciona un proceso y lo envía
    bool (*hay_procesos_esperando_ejecutar)();
    pcb_t * (*obtener_siguiente_proceso_a_ejecutar)();
} planificador_corto_plazo_t;

extern planificador_largo_plazo_t planificador_largo_plazo;
extern planificador_mediano_plazo_t planificador_mediano_plazo;
extern planificador_corto_plazo_t planificador_corto_plazo;

extern planificador_largo_plazo_t planificador_largo_plazo_fifo;
extern planificador_largo_plazo_t planificador_largo_plazo_pmcp;

extern planificador_mediano_plazo_t planificador_mediano_plazo_fifo;
extern planificador_mediano_plazo_t planificador_mediano_plazo_pmcp;

extern planificador_corto_plazo_t planificador_corto_plazo_fifo;
extern planificador_corto_plazo_t planificador_corto_plazo_sjf;
extern planificador_corto_plazo_t planificador_corto_plazo_srt;
extern atomic_int pid;

extern sem_t hay_procesos_pendientes;
extern pthread_mutex_t lock_cantidad_procesos_pendientes;
extern uint32_t cantidad_procesos_pendientes;

void init_planificadores();
void cambiar_estado(pcb_t * proceso, enum estado_proceso estado_nuevo);
void cambiar_estado_con_lock(pcb_t * proceso, enum estado_proceso estado_nuevo);
void crear_proceso_nuevo(char * nombre_archivo_codigo_fuente, uint32_t tamanio_proceso);
void leer_configuracion_memoria();
void finalizar_sistema_memoria();
int inicializar_conexion_memoria();

#endif