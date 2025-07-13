#ifndef __CPU_KERNEL_H
#define __CPU_KERNEL_H

#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include <utils/comunicaciones.h>
#include <utils/locks.h>
#include <utils/logs.h>

#include <ciclo_ejecucion.h>
#include <cpu.h>

extern sem_t sem_interrupcion_esperando_ser_atendida;
extern pthread_mutex_t lock_flag_interrupcion_pendiente;
extern bool interrupcion_pendiente;
extern sem_t sem_ejecucion_finalizada;
extern int socket_despachos;
extern int socket_interrupciones;

void inicializar_semaforos_kernel();
void procesar_despachos();
void procesar_interrupciones();

#endif