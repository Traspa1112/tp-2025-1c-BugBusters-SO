#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <memoria/tlb.h>
#include <stdlib.h>
#include <math.h>

uint32_t obtener_direccion_fisica(uint32_t pid, uint32_t direccion_logica);

void inicializar_mmu(uint32_t cantidad_de_entradas, uint32_t cantidad_niveles, uint32_t tamanio_pagina, algoritmo_reemplazo_tlb_t algoritmo_reemplazo);

#endif // #ifndef __CPU_MEMORIA_MMU_H