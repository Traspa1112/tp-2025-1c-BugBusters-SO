#ifndef __CPU_MEMORIA_MEMORIA_H
#define __CPU_MEMORIA_MEMORIA_H

#include <stdbool.h>
#include <stdint.h>
#include <utils/comunicaciones.h>
#include <memoria/cache.h>

extern uint32_t cantidad_niveles;
extern uint32_t tamanio_pagina;
extern uint32_t entradas_por_tabla;

size_t memoria_tamanio_marco(void);
bool memoria_obtener_instruccion(uint32_t direccion, t_buffer** instruccion);
uint32_t memoria_obtener_marco(uint32_t pid, const uint32_t* const entradas_tabla_pagina, size_t cantidad_entradas);
size_t memoria_escribir(uint32_t pid, uint32_t marco, uint32_t desplazamiento, const char* const data);
size_t memoria_escribir_marco(uint32_t pid, uint32_t marco, const char* const data);
size_t memoria_leer(uint32_t pid, uint32_t marco, uint32_t desplazamiento, size_t tamanio, char* const data);
size_t memoria_leer_marco(uint32_t pid, uint32_t marco, char* data);

/* Inicializa la comunicación y configuración de memoria */
void inicializar_memoria(const char* ip, const char* puerto);

#endif //#ifndef __CPU_MEMORIA_H