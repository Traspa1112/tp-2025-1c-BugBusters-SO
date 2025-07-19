#ifndef __CPU_MEMORIA_FISICA_H
#define __CPU_MEMORIA_FISICA_H

#include <cache.h>
#include <math.h>
#include <mmu.h>
#include <stdbool.h>
#include <stdint.h>

#include <utils/comunicaciones.h>

char * memoria_obtener_instruccion_y_argumentos(uint32_t pid, uint32_t pc);
bool conexion_memoria_obtener_nro_marco(uint32_t pid, uint32_t * entradas_tabla_pagina, uint32_t cantidad_entradas, uint32_t * nro_marco);
bool memoria_fisica_escribir(uint32_t pid, uint32_t nro_marco, uint32_t desplazamiento, char * data, uint32_t tamanio_datos);
bool memoria_fisica_escribir_marco(uint32_t pid, uint32_t marco, char * data);
bool memoria_fisica_leer(uint32_t pid, uint32_t marco, uint32_t desplazamiento, uint32_t tamanio, char * data);
bool memoria_fisica_leer_marco(uint32_t pid, uint32_t marco, char * data);

/* Inicializa la comunicación y configuración de memoria */
void inicializar_memoria_fisica();
#endif