#ifndef __CPU_KERNEL_H
#define __CPU_KERNEL_H
#include <utils/locks.h>

#include <stdbool.h>

extern sem_t sem_interrupcion_esperando_ser_atendida;
extern pthread_mutex_t lock_flag_interrupcion_pendiente;
extern bool interrupcion_pendiente;
extern sem_t sem_ejecucion_finalizada;
extern int socket_despachos;
extern int socket_interrupciones;
extern int pid_actual;

void inicializar_semaforos_kernel();
#endif