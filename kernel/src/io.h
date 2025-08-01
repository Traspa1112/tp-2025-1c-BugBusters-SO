#ifndef KERNEL_IO_H
#define KERNEL_IO_H

#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <procesos.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <utils/comunicaciones.h>
#include <utils/locks.h>

enum Estado_IO {
    LIBRE = 0,
    OCUPADO = 1,
};

typedef struct {
    char * nombre;
    t_queue * procesos_en_espera;
    t_list * instancias;
    pthread_mutex_t lock_lista_instancias;
    pthread_mutex_t lock_queue_procesos;
    sem_t sem_procesos_esperando;
    sem_t sem_instancias_disponibles;
    pthread_t hilo_evaluador;
    volatile bool debe_finalizar;
} io_t;

typedef struct {
    sem_t sem_inicio_ejecucion;
    io_t * modulo;
    enum Estado_IO estado;
    int socket;
} instancia_io_t;

typedef struct {
    pcb_t * proceso;
    uint32_t tiempo;
} proceso_en_espera_t;

extern t_dictionary * modulos_io;
extern pthread_mutex_t lock_modulos_io;

//___Prototipos___: Estas son las únicas funciones que deberían ser accedidas por fuera de io.c. Todas las demás funciones son privadas y no deberían ser accedidas desde fuera.

void init_io();
void * manejar_conexion_inicial_io(void * socket);
void usar_io(pcb_t * pcb, char * nombre_io, uint32_t tiempo);
void finalizar_sistema_io();
void enviar_fin_sistema_io_modulos(void * io_void);
void enviar_fin_sistema_io_instancias(void * instancia_io_void);

void eliminar_instancia_io(instancia_io_t * instancia);
#endif