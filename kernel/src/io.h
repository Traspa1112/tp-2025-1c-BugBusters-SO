#ifndef KERNEL_IO_H
#define KERNEL_IO_H

#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <procesos.h>
#include <pthread.h>
#include <stdint.h>
#include <utils/comunicaciones.h>

enum Estado_IO {
    LIBRE = 0,
    OCUPADO = 1,
};

typedef struct {
    enum Estado_IO estado;
    int socket;
} instancia_io_t;

typedef struct {
    t_queue * procesos_en_espera;
    t_list * instancias;
    pthread_mutex_t semaforo_instancias;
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