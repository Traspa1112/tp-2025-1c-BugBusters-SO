#ifndef KERNEL_CPU_H
#define KERNEL_CPU_H
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <utils/comunicaciones.h>
#include <utils/locks.h>
#include <utils/logs.h>

#include <procesos.h>

enum Estado_CPU {
    CPU_LIBRE = 0,
    CPU_OCUPADO = 1,
};

typedef struct cpu {
    int socket_dispatch;
    int socket_interrupt;
    char * identificador;
    pthread_mutex_t lock_estado;
    enum Estado_CPU estado;
} cpu_t;

extern t_list * cpus;
extern pthread_mutex_t lock_cpus;

void init_cpu();
void * manejar_conexion_inicial_cpu_dispatch(void * _socket);
void * manejar_conexion_inicial_cpu_interrupt(void * _socket);

bool hay_cpus_conectados();
bool hay_cpus_libres();

cpu_t * obtener_cpu_disponible();

void ejecutar_proceso_en_cpu(struct pcb * proceso, cpu_t * cpu);
void ejecutar_procesos_si_es_posible();

void finalizar_sistema_cpu();
void enviar_shutdown_cpus(void * _cpu);
#endif