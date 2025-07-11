#include "tlb.h"
#include <utils/logs.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    uint32_t pagina;
    uint32_t marco;
    long creacion;
    long ultimo_acceso;
    bool valido;
} tlb_entry_t;


static tlb_entry_t** tlb = NULL;
static uint32_t cantidad_entradas;
static algoritmo_reemplazo_tlb_t algoritmo_reemplazo_entradas;

void inicializar_tlb(uint32_t cantidad_de_entradas, algoritmo_reemplazo_tlb_t algoritmo_reemplazo) {
    algoritmo_reemplazo_entradas = algoritmo_reemplazo;
    cantidad_entradas = cantidad_de_entradas;
    if(cantidad_de_entradas == 0) {
        return;
    }

    tlb = (tlb_entry_t**)calloc(cantidad_de_entradas, sizeof(tlb_entry_t));
    if(tlb == NULL) {
        log_error_and_abort(logger, "Error al obtener memoria para la TLB");
    }
}

bool tlb_obtener_marco(uint32_t pagina, uint32_t* marco)
{
    return false;
}

void tlb_guardar_marco(uint32_t pagina, uint32_t marco)
{
    
}