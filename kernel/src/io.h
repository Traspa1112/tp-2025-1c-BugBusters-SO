#ifndef KERNEL_IO_H
#define KERNEL_IO_H

#include <stdint.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <utils/comunicaciones.h>

enum Estado_IO{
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
} io_t;

extern t_dictionary * modulos_io;

//___Prototipos___

void init();
void manejar_conexion_inicial_io(int socket);
char * recibir_string(int socket);
#endif