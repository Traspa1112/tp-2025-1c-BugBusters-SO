#ifndef __CPU_MEMORIA_TLB
#define __CPU_MEMORIA_TLB
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    TLB_FIFO, TLB_LRU
} algoritmo_reemplazo_tlb_t;


void inicializar_tlb(uint32_t cantidad_de_entradas, uint32_t cantidad_niveles, uint32_t tamanio_pagina, algoritmo_reemplazo_tlb_t algoritmo_reemplazo);
uint32_t traducir_pagina_a_marco(uint32_t pid, uint32_t pagina);

#endif __CPU_MEMORIA_TLB // #ifndef __CPU_MEMORIA_TLB