#ifndef KERNEL_CPU_H
#define KERNEL_CPU_H
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <utils/comunicaciones.h>
#include <utils/logs.h>

void init_cpu();
void * manejar_conexion_inicial_cpu_dispatch(void * _socket);
void * manejar_conexion_inicial_cpu_interrupt(void * _socket);
#endif