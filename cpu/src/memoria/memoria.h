#ifndef __CPU_MEMORIA_MEMORIA_H
#define __CPU_MEMORIA_MEMORIA_H
#include <stdbool.h>
#include <stdint.h>
#include <utils/comunicaciones.h>

bool memoria_obtener_instruccion(uint32_t pc, t_buffer** instruccion);

void inicializar_memoria(const char* ip, const char* puerto);

uint32_t memoria_acceso_tabla_paginas(uint32_t pid);

#endif //#ifndef __CPU_MEMORIA_H