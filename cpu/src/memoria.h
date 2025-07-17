#ifndef __MEMORIA_H
#define __MEMORIA_H
#include <stdint.h>

#include <cache.h>
#include <mmu.h>

bool escribir_en_memoria(uint32_t pid, uint32_t direccion_logica, char * datos);
char * leer_de_memoria(uint32_t pid, uint32_t direccion_logica, uint32_t longitud);

#endif