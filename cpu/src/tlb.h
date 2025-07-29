#ifndef __CPU_MEMORIA_TLB
#define __CPU_MEMORIA_TLB
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    TLB_FIFO,
    TLB_LRU
} algoritmo_reemplazo_tlb_t;

void inicializar_tlb();
void finalizar_tlb();
bool tlb_habilitada();

bool tlb_obtener_nro_marco(uint32_t pid, uint32_t pagina, uint32_t * marco);
void tlb_guardar_marco(uint32_t pagina, uint32_t marco);

void tlb_limpiar();

#endif // #ifndef __CPU_MEMORIA_TLB