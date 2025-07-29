#ifndef __CPU_KERNEL_H
#define __CPU_KERNEL_H

#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include <utils/comunicaciones.h>
#include <utils/locks.h>
#include <utils/logs.h>

#include <ciclo_ejecucion.h>

extern int socket_despachos;
extern int socket_interrupciones;

void procesar_despachos();
void procesar_interrupciones();

#endif