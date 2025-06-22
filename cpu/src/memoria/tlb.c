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
static uint32_t cantidad_entradas_tlb;
static uint32_t cantidad_niveles_tlb;
static uint32_t tamanio_pagina_tlb;
static algoritmo_reemplazo_tlb_t algoritmo_reemplazo_entradas;

void inicializar_tlb(uint32_t cantidad_de_entradas, uint32_t cantidad_niveles, uint32_t tamanio_pagina, algoritmo_reemplazo_tlb_t algoritmo_reemplazo) {
    algoritmo_reemplazo_entradas = algoritmo_reemplazo;
    cantidad_entradas_tlb = cantidad_de_entradas;
    if(cantidad_de_entradas == 0) {
        return;
    }

    cantidad_niveles_tlb = cantidad_niveles;
    if(cantidad_niveles_tlb == 0) {
        return;
    }

    tamanio_pagina_tlb = tamanio_pagina;

    tlb = (tlb_entry_t**)calloc(cantidad_de_entradas, sizeof(tlb_entry_t));
    if(tlb == NULL) {
        log_error_and_abort(logger, "Error al obtener memoria para la TLB");
    }
}

static uint32_t consultar_marco_memoria_fisica(uint32_t pid, uint32_t pagina)
{
    return memoria_acceso_tabla_paginas(pid, pagina);
}

static tlb_entry_t* obtener_entrada_libre() {
    tlb_entry_t* entrada = NULL;

    tlb_entry_t* menos_usado = NULL;
    tlb_entry_t* mas_antiguo = NULL;

    for (size_t i = 0; i < cantidad_entradas_tlb; i++)
    {
        tlb_entry_t* entrada_tabla = tlb[i];
        // Busco la primer entrada inválida (libre)
        if(menos_usado == NULL) {
            // Asigno el primero como ultimo usado
            menos_usado = entrada_tabla;
        } else if(menos_usado->ultimo_acceso > entrada_tabla->ultimo_acceso) {
            // Guardo esta entrada si su ultimo acceso es mas viejo
            menos_usado = entrada_tabla;
        }

        if(mas_antiguo == NULL) {
            // Guardo esta entrada si es la primera entrada
            mas_antiguo = entrada_tabla;
        } else if(mas_antiguo->creacion > entrada_tabla->creacion) {
            // Guardo esta entrada si su creacion es anterior a la mas vieja encontrada
            mas_antiguo = entrada_tabla;
        }

        if(!entrada_tabla->valido) {
            entrada = entrada_tabla;
            break;
        }
    }

    if(entrada != NULL) {
        return entrada;
    }

    // Desalojar alguna víctima según el criterio elegido
    switch (algoritmo_reemplazo_entradas)
    {
    case TLB_FIFO:
        mas_antiguo->valido = false;
        entrada = mas_antiguo;
        break;

    case TLB_LRU:
        menos_usado->valido = false;
        menos_usado = entrada;
        break;
    }
    
    return entrada;
}

uint32_t traducir_pagina_a_marco(uint32_t pid, uint32_t pagina) {
    if (cantidad_entradas_tlb == 0)
    {
        return consultar_marco_memoria_fisica(pid, pagina);
    }
    
    for (size_t i = 0; i < cantidad_entradas_tlb; i++)
    {
        tlb_entry_t* entrada = tlb[i];
        // Saltearse paginas invalidas
        if(!entrada->valido) {
            continue;
        }

        if(entrada->pagina != pagina) {
            continue;
        }

        // Para calculo de LRU
        entrada->ultimo_acceso = (long)time(NULL);

        log_info(logger, "PID: %d - TLB HIT - Pagina: %d", pid, pagina);

        // Página encontrada
        return entrada->marco;
    }
    
    log_info(logger, "PID: %d - TLB MISS - Pagina: %d", pid, pagina);
    
    uint32_t marco_memoria_fisica = consultar_marco_memoria_fisica(pid, pagina);
    tlb_entry_t* entrada = obtener_entrada_libre();

    entrada->pagina = pagina;
    entrada->marco = marco_memoria_fisica;
    entrada->creacion = (long)time(NULL);
    // Uso la fecha de ultima creacion como ultimo acceso
    entrada->ultimo_acceso = entrada->creacion;
    entrada->valido = true;

    return pagina;
}