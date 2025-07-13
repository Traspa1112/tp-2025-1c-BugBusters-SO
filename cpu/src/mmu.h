#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <tlb.h>
#include <utils/int.h>
#include <utils/logs.h>

uint32_t obtener_marco(uint32_t pid, uint32_t direccion_logica, uint32_t * desplazamiento);

void inicializar_mmu(uint32_t cantidad_niveles, uint32_t tamanio_pagina, uint32_t entradas_tabla);

#endif // #ifndef __CPU_MEMORIA_MMU_H