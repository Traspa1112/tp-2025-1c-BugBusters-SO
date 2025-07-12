#ifndef CPU_MMU_H_
#define CPU_MMU_H_

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <tlb.h>
#include <stdlib.h>
#include <math.h>

uint32_t obtener_marco(uint32_t pid, uint32_t direccion_logica, uint32_t* desplazamiento);

void inicializar_mmu(uint32_t cantidad_niveles, uint32_t tamanio_pagina, uint32_t entradas_tabla);

#endif // #ifndef CPU_MMU_H_