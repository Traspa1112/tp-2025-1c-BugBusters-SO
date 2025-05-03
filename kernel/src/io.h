#ifndef KERNEL_IO_H
#define KERNEL_IO_H

#include <stdint.h>
#include <commons/collections/list.h>
#include <utils/comunicaciones.h>

enum Estado_IO{
    LIBRE = 0,
    OCUPADO = 1,
};

typedef struct {
    enum Estado_IO estado;
    int socket;
} io_t;

//___Prototipos___

void init();
void manejar_conexion_inicial(int socket);

#endif