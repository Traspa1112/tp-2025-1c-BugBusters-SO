#ifndef __CPU_MEMORIA_TLB
#define __CPU_MEMORIA_TLB
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    TLB_FIFO, TLB_LRU
} algoritmo_reemplazo_tlb_t;

extern uint32_t cantidad_niveles;
extern uint32_t tamanio_pagina;
extern uint32_t entradas_por_tabla;

void inicializar_tlb(uint32_t cantidad_de_entradas, algoritmo_reemplazo_tlb_t algoritmo_reemplazo);
uint32_t traducir_pagina_a_marco(uint32_t pid, uint32_t pagina);

bool tlb_obtener_marco(uint32_t pagina, uint32_t* marco);
void tlb_guardar_marco(uint32_t pagina, uint32_t marco);

#endif // #ifndef __CPU_MEMORIA_TLB