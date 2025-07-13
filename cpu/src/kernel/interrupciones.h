#ifndef __CPU_KERNEL_INTERRUPCIONES_H
#define __CPU_KERNEL_INTERRUPCIONES_H

#include <pthread.h>
#include <string.h>
#include <cpu.h>
#include <utils/comunicaciones.h>

void * procesar_interrupciones(void * _socket);

#endif