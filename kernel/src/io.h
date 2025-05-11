#ifndef KERNEL_IO_H
#define KERNEL_IO_H

#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <procesos.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <utils/comunicaciones.h>

enum Estado_IO {
    LIBRE = 0,
    OCUPADO = 1,
};

typedef struct {
    io_t * modulo;
    enum Estado_IO estado;
    int socket;
} instancia_io_t;

typedef struct {
    t_queue * procesos_en_espera;
    t_list * instancias;
    pthread_mutex_t lock_lista_instancias;
    pthread_mutex_t lock_queue_procesos;
    sem_t sem_procesos_esperando;
    sem_t sem_instancias_disponibles;
    pthread_t hilo_evaluador; // TODO: Buscar mejor nombre. Es el hilo con el while true q evalua si se puede ejecutar algo
} io_t;

typedef struct {
    pcb_t * proceso;
    uint32_t tiempo;
} proceso_en_espera_t;

extern t_dictionary * modulos_io;

//___Prototipos___

void init();
void * manejar_conexion_inicial_io(void * socket);
void usar_io(pcb_t * pcb, char * nombre_io, uint32_t tiempo);
void ejecutar_io_si_es_posible(io_t * modulo);
#endif