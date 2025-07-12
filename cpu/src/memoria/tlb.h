#ifndef __CPU_MEMORIA_TLB
#define __CPU_MEMORIA_TLB
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TLB_FIFO, TLB_LRU
} algoritmo_reemplazo_tlb_t;

void inicializar_tlb(size_t cantidad_de_entradas, algoritmo_reemplazo_tlb_t algoritmo_reemplazo);

bool tlb_obtener_marco(uint32_t pid, uint32_t pagina, uint32_t* marco);
void tlb_guardar_marco(uint32_t pagina, uint32_t marco);

void tlb_limpiar(void);

#endif // #ifndef __CPU_MEMORIA_TLB