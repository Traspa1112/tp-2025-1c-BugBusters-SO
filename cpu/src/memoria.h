#ifndef __CPU_MEMORIA_MEMORIA_H
#define __CPU_MEMORIA_MEMORIA_H

#include <cache.h>
#include <mmu.h>
#include <stdbool.h>
#include <stdint.h>
#include <utils/comunicaciones.h>

size_t memoria_tamanio_marco(void);
char * memoria_obtener_instruccion_y_argumentos(uint32_t pid, uint32_t pc);
bool conexion_memoria_obtener_nro_marco(uint32_t pid, const uint32_t * const entradas_tabla_pagina, size_t cantidad_entradas, uint32_t * nro_marco);
size_t memoria_escribir(uint32_t pid, uint32_t marco, uint32_t desplazamiento, const char * const data);
size_t memoria_escribir_marco(uint32_t pid, uint32_t marco, const char * const data);
size_t memoria_leer(uint32_t pid, uint32_t marco, uint32_t desplazamiento, size_t tamanio, char * const data);
size_t memoria_leer_marco(uint32_t pid, uint32_t marco, char * data);

/* Inicializa la comunicación y configuración de memoria */
void inicializar_memoria(const char * ip, const char * puerto, uint32_t * cant_niveles, uint32_t * tam_pagina, uint32_t * ent_tabla);

#endif