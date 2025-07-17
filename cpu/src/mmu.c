#include <cache.h>
#include <memoria_fisica.h>
#include <mmu.h>
#include <tlb.h>

uint32_t cantidad_niveles;
uint32_t tamanio_pagina;
uint32_t entradas_tabla;

uint32_t obtener_numero_de_pagina(uint32_t direccion_logica) {
    return (uint32_t)floor(direccion_logica / tamanio_pagina);
}

uint32_t obtener_desplazamiento(uint32_t direccion_logica) {
    return (uint32_t)(direccion_logica % tamanio_pagina);
}

uint32_t entrada_tabla_nivel(char nivel, uint32_t nro_pagina, size_t niveles, size_t entradas_tabla, size_t tamanio_pagina) {
    uint32_t exponente = niveles - nivel;
    float base = nro_pagina / tamanio_pagina;
    // FIXME: El calculo está mal
    return (uint32_t)((uint32_t)floor(pow(base, exponente)) % entradas_tabla);
}

bool obtener_nro_marco_memoria(uint32_t pid, uint32_t nro_pagina, uint32_t * nro_marco) {
    uint32_t * entradas = (uint32_t *)calloc(cantidad_niveles, sizeof(uint32_t));

    for (size_t nivel = 0; nivel < cantidad_niveles; nivel++) {
        entradas[nivel] = entrada_tabla_nivel(nivel, nro_pagina, cantidad_niveles, entradas_tabla, tamanio_pagina);
    }

    bool operacion_exitosa = conexion_memoria_obtener_nro_marco(pid, entradas, cantidad_niveles, nro_marco);
    free(entradas);

    return operacion_exitosa;
}

bool obtener_nro_marco(uint32_t pid, uint32_t nro_pagina, uint32_t * nro_marco) {
    if (nro_marco == NULL) {
        return false;
    }

    if (!tlb_obtener_marco(pid, nro_pagina, nro_marco)) {
        bool operacion_exitosa = obtener_nro_marco_memoria(pid, nro_pagina, nro_marco);
        if (!operacion_exitosa) {
            return false;
        }
        tlb_guardar_marco(nro_pagina, nro_marco);
    }

    log_info(logger, "PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid, nro_pagina, *nro_marco);

    return true;
}

void inicializar_mmu(uint32_t cantidad_de_niveles, uint32_t tamanio_de_pagina, uint32_t entradas_por_tabla) {
    cantidad_niveles = cantidad_de_niveles;
    tamanio_pagina = tamanio_de_pagina;
    entradas_tabla = entradas_por_tabla;
}