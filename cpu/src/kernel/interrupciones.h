#ifndef __CPU_KERNEL_INTERRUPCIONES_H
#define __CPU_KERNEL_INTERRUPCIONES_H

#include <pthread.h>
#include <string.h>
#include <cpu.h>
#include <utils/comunicaciones.h>
#include <kernel/kernel.h>

void * procesar_interrupciones(void * _);

#endif