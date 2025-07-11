#ifndef __CPU_MEMORIA_MEMORIA_H
#define __CPU_MEMORIA_MEMORIA_H
#include <stdbool.h>
#include <stdint.h>
#include <utils/comunicaciones.h>

bool memoria_obtener_instruccion(uint32_t direccion, t_buffer** instruccion);
uint32_t memoria_obtener_marco(uint32_t pid, const uint32_t* const entradas_tabla_pagina, size_t cantidad_entradas);
bool memoria_escribir(uint32_t pid, uint32_t marco, size_t length, const char* const buffer);
bool memoria_leer(uint32_t pid, uint32_t marco, size_t length, char** buffer);

void inicializar_memoria(const char* ip, const char* puerto);

#endif //#ifndef __CPU_MEMORIA_H