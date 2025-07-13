#ifndef __CPU_KERNEL_H
#define __CPU_KERNEL_H
#include <utils/locks.h>

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>

extern sem_t sem_interrupcion_esperando_ser_atendida;
extern pthread_mutex_t lock_flag_interrupcion_pendiente;
extern bool interrupcion_pendiente;

void inicializar_semaforos_kernel();
#endif