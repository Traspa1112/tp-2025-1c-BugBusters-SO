#include "tlb.h"
#include <commons/collections/dictionary.h>
#include <stdlib.h>
#include <time.h>
#include <utils/init.h>
#include <utils/logs.h>
#include <utils/timestamp.h>

typedef struct {
    uint32_t marco;
    uint64_t creacion;
    long ultimo_acceso;
} tlb_entry_t;

t_dictionary * tlb = NULL;

size_t cantidad_entradas;
algoritmo_reemplazo_tlb_t algoritmo_reemplazo_entradas;

void inicializar_tlb() {
    cantidad_entradas = config_obtener_int_o_abortar("ENTRADAS_TLB");
    char * algoritmo_reemplazo_str = config_obtener_string_o_abortar("REEMPLAZO_TLB");

    if (strcmp(algoritmo_reemplazo_str, "LRU") == 0) {
        algoritmo_reemplazo_entradas = TLB_LRU;
    } else if (strcmp(algoritmo_reemplazo_str, "FIFO") == 0) {
        algoritmo_reemplazo_entradas = TLB_FIFO;
    } else {
        log_error_and_abort(logger, "[TLB] Algoritmo de reemplazo inválido. Se esperaba [LRU|FIFO], se recibió: %s", algoritmo_reemplazo_str);
    }

    if (cantidad_entradas == 0) {
        return;
    }

    tlb = dictionary_create();
    if (tlb == NULL) {
        log_error_and_abort(logger, "[TLB] Error al obtener memoria para la TLB");
    }
}

void finalizar_tlb() {
    if (tlb_habilitada()) {
        dictionary_destroy_and_destroy_elements(tlb, free);
    }
}

bool tlb_habilitada() {
    return cantidad_entradas > 0;
}

char * obtener_id_entrada(uint32_t pagina, char * id) {
    if (id != NULL) {
        // Necesita 8 dígitos hexadecimales para representar los 32bits y uno más para el nullbyte
        snprintf(id, 9, "%X", pagina);
    }

    return id;
}

bool tlb_obtener_nro_marco(uint32_t pid, uint32_t pagina, uint32_t * marco) {
    if (!tlb_habilitada()) {
        return false;
    }
    if (marco == NULL) {
        log_warning(logger, "[TLB] Se recibió un puntero NULL para guardar el marco correspondiente a la página %u del PID %u. La solicitud será ignorada.", pagina, pid);
        return false;
    }

    /* El ID tiene 5 bytes de largo porque se almacena en hexadecimal:
     * Máximo 4 F (FFFF) + \0 */
    char id[9] = {0};

    tlb_entry_t * entrada = (tlb_entry_t *)dictionary_get(tlb, obtener_id_entrada(pagina, id));
    if (entrada == NULL) {
        log_info(logger, "PID: %u - TLB MISS - Pagina: %u", pid, pagina);
        return false;
    }

    entrada->ultimo_acceso = get_timestamp_ns();

    *marco = entrada->marco;

    log_info(logger, "PID: %u - TLB HIT - Pagina: %u", pid, pagina);
    return true;
}

void guardar_marco(uint32_t pagina, uint32_t marco) {
    /* El ID tiene 9 bytes de largo porque se almacena en hexadecimal:
     * Máximo 8 F (FFFFFFFF) + \0 */
    char id[9] = {0};

    tlb_entry_t * entrada = (tlb_entry_t *)malloc(sizeof(tlb_entry_t));
    if (entrada == NULL) {
        log_error_and_abort(logger, "[TLB] Fallo al guardar entrada en la TLB. Página: %u - Marco: %u", pagina, marco);
    }

    entrada->marco = marco;
    entrada->creacion = get_timestamp_ns();
    entrada->ultimo_acceso = entrada->creacion;

    dictionary_put(tlb, obtener_id_entrada(pagina, id), entrada);
}

void * entrada_mas_antigua(void * ent1, void * ent2) {
    tlb_entry_t * entrada1 = (tlb_entry_t *)dictionary_get(tlb, (char *)ent1);
    tlb_entry_t * entrada2 = (tlb_entry_t *)dictionary_get(tlb, (char *)ent2);

    return (entrada1->creacion < entrada2->creacion) ? ent1 : ent2;
}

char * elegir_victima_fifo() {
    t_list * lista_id_paginas = dictionary_keys(tlb);
    char * victima = (char *)list_get_minimum(lista_id_paginas, entrada_mas_antigua);
    list_destroy(lista_id_paginas);
    return victima;
}

void * entrada_menos_usada(void * ent1, void * ent2) {
    tlb_entry_t * entrada1 = (tlb_entry_t *)dictionary_get(tlb, (char *)ent1);
    tlb_entry_t * entrada2 = (tlb_entry_t *)dictionary_get(tlb, (char *)ent2);

    return (entrada1->ultimo_acceso < entrada2->ultimo_acceso) ? ent1 : ent2;
}

char * elegir_victima_lru() {
    t_list * lista_id_paginas = dictionary_keys(tlb);
    char * victima = (char *)list_get_minimum(lista_id_paginas, entrada_menos_usada);
    list_destroy(lista_id_paginas);
    return victima;
}

char * elegir_victima(void) {
    switch (algoritmo_reemplazo_entradas) {
    case TLB_FIFO:
        return elegir_victima_fifo();
    case TLB_LRU:
        return elegir_victima_lru();
    default:
        log_error_and_abort(logger, "[TLB] No se reconoce el algoritmo de reemplazo de entradas: %d", algoritmo_reemplazo_entradas);
        return NULL;
    }
}

void remover_victima(char * id) {
    dictionary_remove_and_destroy(tlb, id, free);
}

void tlb_guardar_marco(uint32_t pagina, uint32_t marco) {
    if (!tlb_habilitada()) {
        return;
    }

    if (dictionary_size(tlb) < cantidad_entradas) {
        // Guardo página directamente
        guardar_marco(pagina, marco);
        return;
    }

    // TLB llena, a elegir víctimas nomás...
    char * id_victima = elegir_victima();
    if (id_victima != NULL) {
        remover_victima(id_victima);
    }

    guardar_marco(pagina, marco);
}

void tlb_limpiar() {
    if (tlb_habilitada()) {
        dictionary_clean_and_destroy_elements(tlb, free);
        log_trace(logger, "[TLB] Se limpio la TLB");
    }
}