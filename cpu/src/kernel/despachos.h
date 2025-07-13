#ifndef __CPU_KERNEL_DESPACHOS_H
#define __CPU_KERNEL_DESPACHOS_H

#include <cpu.h>
#include <pthread.h>
#include <stdbool.h>
#include <string.h>
#include <utils/comunicaciones.h>
#include <utils/logs.h>
#include <kernel/kernel.h>

void * procesar_despachos(void * _);

#endif